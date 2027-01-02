// Which clips of fingers and face show while a body clip plays, and how much of each. The original has a sequence for many of its body clips
// (common/anime/FHSequence/bin); for the others, such as standing and running, it takes turns with a few general ones by the player's mood.
// Source: PES2021.exe 1.01.00 (0x141ED48F0 tables, 0x141EBB160, 0x141EBB640, 0x141EBAC80, 0x141EBA8C0 choice at a time, 0x141EB9A30 course, 0x141EB7930 change).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace pes::scene {

struct Showing {
  int clip = 0;  // number among the clips of hands, faces or additions to a face
  float seconds = 0, share = 0;
};
// At most four at once. The first is the ground, each later one is laid over the ones before with its share.
struct Layers {
  std::array<Showing, 4> on{};
  int count = 0;
  void put(const Showing& one) { if (count < 4) on[size_t(count++)] = one; }
};

class Sequences {
 public:
  // The files of the folder, little-endian rows of 12 bytes (the last two: 8).
  struct Files { std::span<const uint8_t> face_adds, faces, left_hands, right_hands, hits, about; };
  explicit Sequences(const Files& files);  // throws std::runtime_error on a clip out of range

  struct Line {
    int clip = 0;
    float first = 0, last = 0;       // of the sequence, seconds
    float from = 0, to = 0;          // of the clip
    float share = 1, in = 0, out = 0;  // of an addition to the face: how much at most, and seconds until it is there and gone
  };
  struct Sequence {
    std::vector<Line> faces, face_adds, left, right;
    bool listed = false;             // some file says something about it
    int number = 0, kind = 0;
    float hit = 0;                   // when the ball is touched, seconds
    bool other_face = false, other_left = false, other_right = false;  // takes one of others() of its kind instead
  };
  const Sequence* of(int body_clip) const;  // nullptr: none
  const std::vector<Sequence>& others() const { return others_; }
  const Sequence* of(int index, bool other) const;
  int general(int place) const { return general_.at(size_t(place)); }   // of the 17 for the moods: which of others()

  static constexpr std::array<std::array<int, 2>, 17> kGeneral{{{2564, 0}, {2565, 1}, {3318, 0}, {3319, 0}, {3320, 0}, {3321, 0}, {3322, 0}, {3340, 1}, {3341, 1}, {6, 2},
                                                                {2120, 3}, {2122, 4}, {2098, 5}, {2097, 6}, {3530, 7}, {3318, 7}, {3320, 7}}};  // number, mood; 0x142B67EF0

 private:
  std::vector<Sequence> own_, others_;
  std::array<int, 17> general_{};
};

Layers playing(std::span<const Sequences::Line> lines, float seconds);
Layers adds_playing(std::span<const Sequences::Line> lines, float seconds);

// His eyes: now and then they shut for a moment. Source: 0x141EB8310.
struct Blink {
  float share = 0;          // how far they are shut, 0 to 1
  // One frame of the match, which lasts `frame` seconds. `may`: not while he still has the ball to touch. `clock`: seconds that his present sequences have shown;
  // how long the eyes stay open goes by it.
  void step(bool may, float clock, float frame);

 private:
  bool shuts_ = false;
  float wait_ = 0;
};

// Of one player. It only follows what his body plays.
class Gestures {
 public:
  enum Mood { calm = 0, near_ball = 1, exhausted = 7 };  // 2 to 6: states outside play
  // Once for each frame of the match, or for several together. `seconds`: how long his present clip has played; `passed`: since the last call.
  void follow(const Sequences& all, int body_clip, float seconds, bool mirrored, int mood, float passed);

  Layers face(const Sequences& all) const;
  Layers face_adds(const Sequences& all) const;
  Layers hand(const Sequences& all, bool right) const;
  float clock() const { return since_ > 0 ? since_ + general_since_ : 0; }  // for Blink

 private:
  struct Part {
    int index = -1;
    bool other = false;
    float at = 0;
  };
  struct Turns {                     // he takes the ones of a kind in turn
    Part now, before;
    int chosen_for = -1;
    float shift = 0;
    std::array<uint8_t, 32> last{};  // by kind
  };
  Layers layers(const std::optional<Layers>& now, const std::optional<Layers>& before) const;
  void choose(Turns& turns, const Sequences& all, bool Sequences::Sequence::*other, int body_clip);

  Turns face_, left_, right_;
  int clip_ = -1, general_ = -1, mood_ = -1;
  bool mirrored_ = false, now_mirrored_ = false, before_mirrored_ = false;
  float since_ = 0, general_since_ = 0;
  std::array<float, 4> general_at_{};  // face, additions, left, right: each stops at its own end
  std::array<bool, 4> general_done_{};
};

}  // namespace pes::scene
