// What the game knows about each body clip besides its motion: when and where the ball is touched, when it may be left, how far the body turns, which foot
// stands (common/anime/Mbinfo/bin). One file per table, packed records without a header, little-endian; the first bits hold the clip number less a base.
// Layouts from the game's unpackers (0x1406AC4D0 to 0x1406AE670) and readers (0x1406AF460 to 0x1406B20C0); docs/me/animation.md.
// fidelity: every value read here equals the original's reader for every clip (motion_data_check).
//
// Lengths are centimetres, frames count 30 per second. A clip without a record of a kind has the record's default: that is what the game computes from
// a record of zeros. Only what the ported rules read is here; the other tables and fields are described in the notes.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <string_view>
#include <vector>

#include "formats/anim/clip.h"

namespace pes::anim {

// Parts of the body as the tables number them: 1 to 3 and 4 to 6 the legs (1, 4 foot; probable), 11 to 14 and 15 to 18 the arms. In a mirrored clip left and
// right change places.
uint8_t mirrored_part(uint8_t part);

struct ClipEnd {  // Animation
  int blend_out = 0;          // from this frame on the next movement may take over
  Point way_at_blend_out;     // of the root; no height
  Point way_at_first_frame;
  int way_turn = -360;        // degrees that the root's way turns in the clip (probable)
  bool derived = false;       // bit 21 of the second word; meaning not established
  bool has_derivations = false;
};
struct Touch {  // HitData: a touch of the ball that the movement is made for
  int frame = 0;
  uint8_t part = 1;
  int reach_from = 0, reach_to = 0;  // frames in which the body part is drawn to the ball
  Point reach_target;                // of the body part
  Point ball;                        // from the root
  Point way;                         // of the root
  Point way_step;                    // of the root in the frame of the touch
  float body_angle = 0;
  std::array<float, 6> margins{};    // how far the ball may be off: to the sides (0, 1; they change places in a mirrored clip), then not established
  Point offset;                      // from the ankle to the point of the foot that meets the ball, in the axes of foot_point (limb.h)
};
struct SubTouch {  // SubHitData: another point of the same movement at which the ball may be met
  int frame = 1;
  uint8_t touch = 0;  // the Touch it belongs to
  Point ball, way;
};
struct Hold {  // HoldData: the ball is in his hands from `from` to `to`
  int from = 0, to = 4;
  uint8_t part = 8;  // the hand that it is fixed to, as in Touch
  Point offset;      // from the wrist to the ball, in the original's axes of a hand
};
struct Jump {
  int from = 0, to = 2;
};
struct Danger {  // DangerData: he reaches out with a limb from `from` to `to`
  int from = 0, to = 8;
};
struct OwnForm {  // PersonalizedData: where the player's own form of running is laid over the movement
  bool other_case = false;  // nothing read so far asks for these records
  bool trunk = false, left_arm = false, right_arm = false;
};
struct Cancel {  // the movement may be left for another one here
  int frame = 0;
  Point way;
};
struct BodyTurn {  // RotData
  int angle = -878;  // degrees
  int from = -517, to = 1;
};
struct Step {  // FootType: a foot comes down
  int frame = 0;
  uint8_t foot = 0;  // 0 to 3
};
struct Follow {  // DemoConnectData: here another movement may be joined on in the middle of a stride
  int frame = 0;
  uint8_t stride = 0;  // 0 to 15; the rules read so far ask for 2 to 4. Meaning of the numbers not established
};
struct Pivot {  // PivothitInfo: the foot that stands beside the ball at the touch
  int from = 0, to = 1;    // it comes down, and goes up again
  int planned = 0;         // frame in which `place` is meant
  bool right = false, on_toes = false;
  Point place;             // of the ankle, from the root
};
struct Stand {  // PivotInfo: a foot is on the ground
  int from = 0, to = 0;
  bool right = false;      // of the clip as it is stored
  bool as_shown = false;   // the clip's own height of the ankle is kept
};
struct BallWay {  // BallData: where the ball may come from, degrees
  float level_least = 0, level_most = 0;    // to the sides; they change places, negated, in a mirrored clip
  float height_least = 0, height_most = 0;  // from below and from above (which is which is probable)
};

// The game's number for "no clip"; its record counts as one of each kind, with the default values.
inline constexpr int kNoClip = 4389;

// Records of all clips, those of one clip in the order of the file.
template <typename T>
class ClipTable {
 public:
  ClipTable() = default;
  ClipTable(const std::vector<std::vector<T>>& clips) : first_{0} {
    for (const auto& records : clips) {
      records_.insert(records_.end(), records.begin(), records.end());
      first_.push_back(static_cast<uint32_t>(records_.size()));
    }
  }

  std::span<const T> of(int clip) const {
    if (clip < 0 || static_cast<size_t>(clip) + 1 >= first_.size()) return {};
    return {records_.data() + first_[static_cast<size_t>(clip)], records_.data() + first_[static_cast<size_t>(clip) + 1]};
  }
  // The record's default when the clip has none with this number.
  T at(int clip, size_t number = 0) const {
    const auto all = of(clip);
    return number < all.size() ? all[number] : T{};
  }

 private:
  std::vector<T> records_;
  std::vector<uint32_t> first_;
};

struct MotionInfo {
  ClipTable<ClipEnd> ends;
  ClipTable<Touch> touches;
  ClipTable<SubTouch> sub_touches;
  ClipTable<Hold> holds;
  ClipTable<Jump> jumps;
  ClipTable<Danger> dangers;
  ClipTable<OwnForm> own_forms;
  ClipTable<Cancel> cancels;
  ClipTable<BodyTurn> turns;
  ClipTable<Step> steps;
  ClipTable<Follow> follows;
  ClipTable<BallWay> ball_ways;
  ClipTable<Pivot> pivots;
  ClipTable<Stand> stands;
};

// `file(name)` gives the content of common/anime/Mbinfo/bin/<name>.bin. Throws Error when a size is no multiple of the record's.
MotionInfo read_motion_info(const std::function<std::vector<uint8_t>(std::string_view name)>& file);

// Frames of the match (`rate` per second, 54 in a normal match) that `clip_frames` take at this playback speed (0x1406AFF30); speeds up to 0 count as 1.
inline int match_frames(int clip_frames, float speed, float rate) {
  const float doubled = static_cast<float>(clip_frames) + static_cast<float>(clip_frames);
  return static_cast<int>(doubled / (speed <= 0.0f ? 1.0f : speed) * (rate / 60.0f) + 0.5f);
}

}  // namespace pes::anim
