#include "scene/gestures.h"

#include <algorithm>
#include <bit>
#include <functional>
#include <map>
#include <stdexcept>

#include "formats/anim/bytes.h"

namespace pes::scene {
namespace {

constexpr int kBodyClips = 4389, kFirstClip = -216;  // the files' body clips start there: below 0 stand the sequences that several clips share
constexpr size_t kMostOthers = 218;
constexpr float kChange = 0.275f;                    // seconds until a new body clip's hands and face show alone
constexpr float kAtLeast = 1e-4f;
float length(float seconds) { return seconds > 0 ? seconds : kAtLeast; }
float part_of_one(float share) { return std::clamp(share, 0.0f, 1.0f); }

}  // namespace

Sequences::Sequences(const Files& files) : own_(size_t(kBodyClips)) {
  std::map<int, size_t> order;  // the shared ones are numbered as they first appear
  const auto sequence = [&](int clip) -> Sequence& {
    if (clip >= kBodyClips) throw std::runtime_error("gestures: a body clip the game does not have");
    if (clip >= 0) return own_[size_t(clip)];
    const auto [at, fresh] = order.emplace(clip, others_.size());
    if (fresh) others_.emplace_back();
    if (others_.size() > kMostOthers) throw std::runtime_error("gestures: too many shared sequences");
    return others_[at->second];
  };
  const auto rows = [](std::span<const uint8_t> file, size_t size, auto&& use) {
    if (file.size() % size != 0) throw std::runtime_error("gestures: a file of another size");
    for (size_t at = 0; at < file.size(); at += size) use(anim::u32(file, at), anim::u32(file, at + 4), size > 8 ? anim::u32(file, at + 8) : 0u);
  };
  const auto bits = [](uint32_t word, int from, uint32_t mask) { return int(word >> from & mask); };
  const auto s = [](int frames) { return float(frames) / 30.0f; };
  const auto known = [](Sequence& q, int number) { q.listed = true, q.number = number; };
  rows(files.face_adds, 12, [&](uint32_t a, uint32_t b, uint32_t c) {
    Sequence& q = sequence(bits(a, 0, 0x7FF) - 164);
    q.face_adds.push_back({bits(b, 22, 15) + 2, s(bits(b, 0, 0x3FF)), s(bits(a, 22, 0x3FF) + 11), s(bits(b, 31, 1)), s(bits(b, 10, 63) + 1), std::bit_cast<float>(c), s(bits(b, 26, 15)), s(bits(b, 16, 63))});
    known(q, bits(a, 11, 0x7FF) + 105);
  });
  rows(files.faces, 12, [&](uint32_t a, uint32_t b, uint32_t c) {
    Sequence& q = sequence(bits(a, 0, 0x1FFF) + kFirstClip);
    q.faces.push_back({bits(c, 10, 255), s(bits(b, 20, 0x3FF) - 27), s(bits(b, 10, 0x3FF) - 7), s(bits(c, 0, 0x3FF)), s(bits(b, 0, 0x3FF) + 1)});
    known(q, bits(a, 13, 0xFFF));
  });
  rows(files.left_hands, 12, [&](uint32_t a, uint32_t b, uint32_t c) {
    Sequence& q = sequence(bits(a, 0, 0x1FFF) + kFirstClip);
    q.left.push_back({bits(b, 20, 255), s(bits(b, 10, 0x3FF) - 11), s(bits(b, 0, 0x3FF) - 8), s(bits(c, 5, 31) - 1), s(bits(a, 25, 63))});
    known(q, bits(a, 13, 0xFFF));
  });
  rows(files.right_hands, 12, [&](uint32_t a, uint32_t b, uint32_t) {
    Sequence& q = sequence(bits(a, 0, 0x1FFF) + kFirstClip);
    q.right.push_back({bits(b, 20, 255), s(bits(b, 10, 0x3FF) - 11), s(bits(b, 0, 0x3FF) - 9), s(bits(b, 28, 15) - 1), s(bits(a, 25, 127))});
    known(q, bits(a, 13, 0xFFF));
  });
  rows(files.hits, 8, [&](uint32_t a, uint32_t b, uint32_t) {
    Sequence& q = sequence(bits(a, 0, 0x1FFF) + kFirstClip);
    q.hit = s(bits(b, 0, 255));
    known(q, bits(a, 13, 0xFFF) + 17);
  });
  rows(files.about, 8, [&](uint32_t a, uint32_t b, uint32_t) {
    Sequence& q = sequence(bits(a, 0, 0x1FFF) + kFirstClip);
    q.kind = bits(a, 25, 31), q.other_face = bits(b, 1, 1), q.other_left = bits(a, 31, 1), q.other_right = bits(a, 30, 1);
    known(q, bits(a, 13, 0xFFF));
  });
  for (size_t i = 0; i < kGeneral.size(); ++i) {
    const auto at = std::ranges::find(others_, kGeneral[i][0], &Sequence::number);
    if (at == others_.end()) throw std::runtime_error("gestures: a general sequence is missing");
    general_[i] = int(at - others_.begin());
  }
}

const Sequences::Sequence* Sequences::of(int body_clip) const { return of(body_clip, false); }
const Sequences::Sequence* Sequences::of(int index, bool other) const {
  const auto& list = other ? others_ : own_;
  return index >= 0 && size_t(index) < list.size() && list[size_t(index)].listed ? &list[size_t(index)] : nullptr;
}

Layers playing(std::span<const Sequences::Line> lines, float t) {
  Layers out;
  if (t < 0) return out;
  float ended = 0;  // the line before, among those that play
  for (size_t i = 0; i < lines.size(); ++i) {
    const auto& l = lines[i];
    if (t < l.first || (i + 1 < lines.size() && t > l.last)) continue;  // the last one goes on
    Showing now{l.clip, (t - l.first) / length(l.last - l.first) * length(l.to - l.from) + l.from, 1};
    if (out.count > 0) {
      now.share = part_of_one((t - l.first) / length(ended - l.first));
      out.on[size_t(out.count - 1)].share = 1 - now.share;
    }
    out.put(now);
    if (out.count == 4) return out;
    ended = l.last;
  }
  if (out.count > 0) return out;
  for (size_t i = 1; i < lines.size(); ++i) {
    const auto &from = lines[i - 1], &to = lines[i];
    if (t < from.last || t > to.first) continue;
    const float share = part_of_one((t - from.last) / length(to.first - from.last));
    out.put({from.clip, from.to, 1 - share}), out.put({to.clip, to.from, share});
    break;
  }
  return out;
}

Layers adds_playing(std::span<const Sequences::Line> lines, float t) {
  Layers out;
  if (t < 0) return out;
  for (size_t i = 0; i < lines.size() && out.count < 4; ++i) {
    const auto& l = lines[i];
    if (t < l.first || (i + 1 < lines.size() && t > l.last)) continue;
    const float goes = l.last - length(l.out);
    const float share = t >= goes ? 1 - part_of_one((t - goes) / length(l.out)) : part_of_one((t - l.first) / length(l.in));
    out.put({l.clip, (t - l.first) / length(l.last - l.first) * length(l.to - l.from) + l.from, share * l.share});
  }
  return out;
}

void Blink::step(bool may, float clock, float frame) {
  constexpr std::array<float, 22> kOpen{0.5f, 0.7f, 0.3f, 2.5f, 0.9f, 1.8f, 1.0f, 2.7f, 3.3f, 1.3f, 2.0f, 3.1f, 1.5f, 0.6f, 2.3f, 0.2f, 3.2f, 1.4f, 1.1f, 2.9f, 0.4f, 1.6f};  // 0x142B68AC0
  constexpr float kPerFrame = 1.0f / 3;
  const float open = kOpen[uint8_t(int64_t(clock * 10)) % kOpen.size()];
  const auto waited = [&] { return (wait_ -= frame) < 0; };
  if (!may) {
    share = std::max(0.0f, share - kPerFrame), shuts_ = false, wait_ = open;
  } else if (shuts_) {
    share += kPerFrame;
    if (share <= 1) return;
    share = 1;
    if (waited()) shuts_ = false, wait_ = open;
  } else {
    share = std::max(0.0f, share - kPerFrame);
    if (waited()) shuts_ = true, wait_ = frame;
  }
}

void Gestures::choose(Turns& turns, const Sequences& all, bool Sequences::Sequence::*other, int body_clip) {
  const Sequences::Sequence& own = *all.of(body_clip);
  if (!(own.*other)) {
    turns.now = {body_clip, false, 0}, turns.shift = 0;
  } else {
    uint8_t& last = turns.last[size_t(own.kind)];
    const auto& others = all.others();
    // Kind 0 never moves on: the original leaves its search there.
    if (turns.chosen_for != body_clip && own.kind != 0)
      for (size_t tried = 0, i = size_t(last) + 1; tried < others.size(); ++tried, ++i) {
        if (i >= others.size()) i = 0;
        if (others[i].listed && others[i].kind == own.kind) { last = uint8_t(i); break; }
      }
    turns.shift = others[last].hit - own.hit;
    turns.now = {int(last), true, std::max(0.0f, turns.shift)};
  }
  turns.chosen_for = body_clip;
}

void Gestures::follow(const Sequences& all, int body_clip, float seconds, bool mirrored, int mood, float passed) {
  if (seconds < 0) return;
  const auto leave = [&] {
    for (Turns* t : {&face_, &left_, &right_}) t->before = t->now;
    before_mirrored_ = now_mirrored_, since_ = 0;
  };
  if (all.of(body_clip)) {
    if (general_ <= 0 && clip_ == body_clip && mirrored_ == mirrored) {
      since_ += passed;
    } else {
      leave();
      clip_ = body_clip, mirrored_ = now_mirrored_ = mirrored, general_ = -1, general_since_ = 0;
      choose(face_, all, &Sequences::Sequence::other_face, body_clip);
      choose(left_, all, &Sequences::Sequence::other_left, body_clip);
      choose(right_, all, &Sequences::Sequence::other_right, body_clip);
    }
    for (Turns* t : {&face_, &left_, &right_}) t->now.at = std::max(0.0f, seconds + t->shift);
    return;
  }
  const auto end = [](const std::vector<Sequences::Line>& lines) {
    float last = 0;
    for (const auto& l : lines) last = std::max(last, l.last);
    return last;
  };
  general_since_ += passed;
  if (general_ >= 0) {
    const Sequences::Sequence& q = all.others()[size_t(all.general(general_))];
    const std::array<float, 4> ends{end(q.faces), end(q.face_adds), end(q.left), end(q.right)};
    for (size_t i = 0; i < 4; ++i)
      if ((general_at_[i] += passed) > ends[i]) general_at_[i] = ends[i], general_done_[i] = true;
  }
  int next = -1;
  if (general_ < 0 || (mood_ != mood && general_since_ >= 0.2f) || std::ranges::all_of(general_done_, std::identity{})) {
    constexpr int kAll = int(Sequences::kGeneral.size());
    for (int i = 0, at = general_; i < kAll; ++i) {
      at = at + 1 < kAll ? at + 1 : 0;
      if (Sequences::kGeneral[size_t(at)][1] != mood) continue;
      next = at;
      if (at != general_) break;
    }
  }
  if (next < 0) {
    since_ = face_.now.at = general_at_[0], left_.now.at = general_at_[2], right_.now.at = general_at_[3];
    return;
  }
  leave();
  general_ = next, mood_ = mood, general_since_ = 0, general_at_ = {}, general_done_ = {}, now_mirrored_ = false;
  for (Turns* t : {&face_, &left_, &right_}) t->now = {all.general(next), true, 0}, t->chosen_for = all.general(next);
}

// The sequences of the clip before go out while those of the new one come: first those, then these, four at most.
Layers Gestures::layers(const std::optional<Layers>& now, const std::optional<Layers>& before) const {
  const Layers fresh = now.value_or(Layers{});
  if (since_ >= kChange || !before) return fresh;
  const float share = std::min(1.0f, since_ / kChange);
  Layers out = *before;
  for (Showing& s : out.on) s.share *= 1 - share;
  for (int i = 0; i < fresh.count; ++i) out.put({fresh.on[size_t(i)].clip, fresh.on[size_t(i)].seconds, fresh.on[size_t(i)].share * share});
  return out;
}

Layers Gestures::face(const Sequences& all) const {
  const auto of = [&](const Part& p) { const auto* q = all.of(p.index, p.other); return q ? std::optional(playing(q->faces, p.at)) : std::nullopt; };
  return layers(of(face_.now), of(face_.before));
}
Layers Gestures::face_adds(const Sequences& all) const {
  const auto of = [&](const Part& p) { const auto* q = all.of(p.index, p.other); return q ? std::optional(adds_playing(q->face_adds, p.at)) : std::nullopt; };
  return layers(of(face_.now), of(face_.before));
}
Layers Gestures::hand(const Sequences& all, bool right) const {
  const Turns& turns = right ? right_ : left_;
  const auto of = [&](const Part& p, bool mirrored) {
    const auto* q = all.of(p.index, p.other);
    return q ? std::optional(playing(mirrored == right ? q->left : q->right, p.at)) : std::nullopt;  // a mirrored clip: the hands change places
  };
  return layers(of(turns.now, now_mirrored_), of(turns.before, before_mirrored_));
}

}  // namespace pes::scene
