// The music of the menus: a page asks for a kind of music, and this changes over to it as the original does. A kind is one of the lists of songs, one cue of
// its own, or silence. Which pages ask for what, and what the kinds are called, is not known here.
#pragma once
#include <cstdint>
#include <functional>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "audio/mixer.h"

namespace pes::audio {

struct Song {
  std::string cue;
  int id = 0;
  uint32_t offset_ms = 0;        // where it begins when its list begins within songs
  uint32_t remain_ms = 0;        // it ends when so little of it is left
  uint32_t fade_ms = 0, wait_ms = 0;   // dies away so long; the next one begins after that
};
struct SongList { std::vector<Song> songs; bool within = false; };   // within: the first one begins at its offset

struct MusicKind {
  enum class Way : uint8_t { list, cue, silence } way = Way::silence;
  size_t list = 0;
  std::string cue;
  bool operator==(const MusicKind&) const = default;
};

// The order of a round: every song once, by chance; the first is never `last`, the song that was heard before it. Empty list: empty.
std::vector<size_t> song_order(size_t songs, std::optional<size_t> last, std::mt19937& lots);

class Music {
 public:
  // `find` gives a cue ready to play, or nothing when it is not there. seed: of the order of songs, which nothing else may depend on.
  Music(Mixer& mixer, std::function<std::optional<Sound>(const std::string&)> find, uint32_t seed);

  void set_lists(std::vector<SongList> lists);   // a list that plays goes on with its song and takes the next one from here
  void ask(const MusicKind& kind) { wanted_ = kind; }
  void step(uint32_t now_ms);                    // once for each picture
  const MusicKind& kind() const { return playing_; }
  // The song that plays, once its first sound is out.
  std::optional<int> song() const;
  Mixer::Handle handle() const { return handle_; }   // of what plays

 private:
  enum class State : uint8_t { still, pause, plays, between };
  void begin(uint32_t fade_ms, uint32_t now_ms);
  void begin_song(uint32_t fade_ms, bool at_offset);
  void next_song();

  Mixer& mixer_;
  std::function<std::optional<Sound>(const std::string&)> find_;
  std::mt19937 lots_;
  std::vector<SongList> lists_;
  MusicKind wanted_, playing_;
  State state_ = State::still;
  uint32_t until_ = 0, fade_in_ = 0;
  Mixer::Handle handle_ = 0;
  Song song_;
  std::optional<size_t> index_;                  // of song_ in its list
  std::vector<size_t> order_;                    // of this round, what is still to come last
  uint32_t length_ms_ = 0;
};

}  // namespace pes::audio
