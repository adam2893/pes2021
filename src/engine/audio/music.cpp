#include "audio/music.h"

#include <algorithm>

namespace pes::audio {
namespace {

using Way = MusicKind::Way;

// Change from one kind to another: how long the old one dies away, when the new one begins (counted from the same moment), how long it comes in. All in
// thousandths of a second, as the original's table of nine has them (FINDINGS "Sound"; probable).
struct Change { uint32_t out, pause, in; };
constexpr Change kChanges[3][3]{
    {{0, 0, 0}, {2000, 2000, 0}, {4000, 0, 0}},           // from a list to a list, a cue, silence
    {{2000, 2000, 0}, {2000, 2000, 0}, {2500, 0, 0}},     // from a cue
    {{0, 0, 1000}, {0, 0, 1000}, {0, 0, 0}},              // from silence
};

size_t below(size_t n, std::mt19937& lots) { return n < 2 ? 0 : std::uniform_int_distribution<size_t>(0, n - 1)(lots); }

}  // namespace

std::vector<size_t> song_order(size_t n, std::optional<size_t> last, std::mt19937& lots) {
  if (n == 0) return {};
  std::vector<size_t> order;
  std::vector<bool> taken(n);
  // After each song the next is looked for from a place drawn by chance on: the first that is neither this song nor one that has been placed.
  const auto after = [&](size_t current) {
    size_t i = (below(n - 1, lots) + 1) % n;
    while (i == current || taken[i]) i = (i + 1) % n;
    return i;
  };
  order.push_back(last && *last < n && n > 1 ? after(*last) : below(n, lots));
  taken[order.back()] = true;
  while (order.size() < n) { order.push_back(after(order.back())); taken[order.back()] = true; }
  return order;
}

Music::Music(Mixer& mixer, std::function<std::optional<Sound>(const std::string&)> find, uint32_t seed) : mixer_(mixer), find_(std::move(find)), lots_(seed) {}

void Music::set_lists(std::vector<SongList> lists) {
  lists_ = std::move(lists);
  order_.clear();
  index_.reset();
  if (playing_.way == Way::list && state_ == State::plays && playing_.list < lists_.size()) {
    const auto& songs = lists_[playing_.list].songs;
    const auto at = std::find_if(songs.begin(), songs.end(), [&](const Song& s) { return s.cue == song_.cue; });
    if (at != songs.end()) index_ = size_t(at - songs.begin());
  }
}

std::optional<int> Music::song() const {
  if (playing_.way != Way::list || state_ != State::plays || !mixer_.position_ms(handle_)) return std::nullopt;
  return song_.id;
}

void Music::begin_song(uint32_t fade_ms, bool at_offset) {
  const auto sound = find_(song_.cue);
  handle_ = 0;
  length_ms_ = 0;
  if (!sound) return;
  length_ms_ = sound->cue.length_ms;
  try { handle_ = mixer_.start(*sound, at_offset && song_.offset_ms < length_ms_ ? song_.offset_ms : 0, fade_ms); } catch (const hca::Error&) {}   // a damaged song is passed over
}

void Music::next_song() {
  const auto& songs = lists_[playing_.list].songs;
  if (order_.empty()) { order_ = song_order(songs.size(), index_, lots_); std::reverse(order_.begin(), order_.end()); }
  index_ = order_.back();
  order_.pop_back();
  song_ = songs[*index_];
}

void Music::begin(uint32_t fade_ms, uint32_t now_ms) {
  state_ = State::still;
  if (playing_.way == Way::cue) {
    song_ = {playing_.cue};
    begin_song(fade_ms, false);
    state_ = State::plays;
  } else if (playing_.way == Way::list && playing_.list < lists_.size() && !lists_[playing_.list].songs.empty()) {
    order_.clear();
    next_song();
    begin_song(fade_ms, lists_[playing_.list].within);
    state_ = State::plays;
  }
  until_ = now_ms;
}

void Music::step(uint32_t now_ms) {
  const auto due = [&] { return int32_t(now_ms - until_) >= 0; };
  if (wanted_ != playing_) {
    const Change& c = kChanges[size_t(playing_.way)][size_t(wanted_.way)];
    mixer_.stop(handle_, c.out);
    handle_ = 0;
    playing_ = wanted_;
    index_.reset();
    state_ = State::pause;
    until_ = now_ms + c.pause;
    fade_in_ = c.in;
  }
  if (state_ == State::pause && due()) begin(fade_in_, now_ms);
  if (playing_.way != Way::list || playing_.list >= lists_.size()) return;
  const bool some = !lists_[playing_.list].songs.empty();
  if (state_ == State::still && some) begin(0, now_ms);   // songs were chosen while it was silent
  if (state_ == State::plays) {
    const auto at = mixer_.position_ms(handle_);
    if (!mixer_.plays(handle_) || (length_ms_ && at && *at + song_.remain_ms >= length_ms_)) {
      mixer_.stop(handle_, song_.fade_ms);
      handle_ = 0;
      state_ = State::between;
      until_ = now_ms + std::max<uint32_t>(song_.wait_ms, 1);
    }
  }
  if (state_ == State::between && due()) {
    if (!some) { state_ = State::still; return; }
    next_song();
    begin_song(0, false);
    state_ = State::plays;
  }
}

}  // namespace pes::audio
