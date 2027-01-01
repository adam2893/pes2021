#include "match/save_touch.h"

#include <initializer_list>

#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr int32_t kLeftHand = 14, kRightHand = 18;
constexpr bool is_hand(int32_t part) { return part == kLeftHand || part == kRightHand; }
constexpr uint32_t bits(std::initializer_list<int32_t> parts) {
  uint32_t all = 0;
  for (const int32_t part : parts) all |= part_bit(part);
  return all;
}

// What the ball flies through from the start on in some movements: for either side, for a mirrored one, for the others.
struct Through {
  SaveKind kind;
  int32_t first, last;
  uint32_t always, mirrored, plain;
  bool in_late_block = true;
};
constexpr Through kThroughs[] = {
    {SaveKind::scoops_out, 1568, 1568, bits({7, 1, 4}), bits({6, 5}), bits({2, 3})},
    {SaveKind::scoops_out, 1575, 1576, bits({8, 7, 10}), bits({4, 5, 6, 14, 13}), bits({1, 2, 3, 18, 17})},
    {SaveKind::scoops_out, 1584, 1584, bits({8, 7, 10}), bits({4, 5, 6, 14, 13}), bits({1, 2, 3, 18, 17})},
    {SaveKind::scoops_out, 1578, 1578, bits({10, 8, 16, 12, 4, 1, 5, 2, 13, 17}), bits({14}), bits({18})},
    {SaveKind::scoops_out, 1598, 1598, bits({10, 8, 16, 12, 4, 1, 5, 2, 13, 17}), bits({14}), bits({18})},
    {SaveKind::scoops_out, 1588, 1588, 0, bits({14, 13}), bits({18, 17})},
    {SaveKind::scoops_out, 1634, 1634, 0, bits({14, 13}), bits({18, 17})},
    {SaveKind::scoops_out, 1599, 1599, bits({16, 12}), 0, 0},
    {SaveKind::scoops_out, 1631, 1633, 0, bits({17}), bits({13})},
    {SaveKind::deflects, 1467, 1467, 0, bits({14, 13}), bits({18, 17})},
    {SaveKind::deflects, 1497, 1497, 0, bits({14, 13}), bits({18, 17})},
    {SaveKind::deflects, 1667, 1667, 0, bits({14, 13}), bits({18, 17})},
    {SaveKind::deflects, 1674, 1674, 0, bits({14, 13}), bits({18, 17})},
    {SaveKind::deflects, 1524, 1525, bits({7}), 0, 0, false},
    {SaveKind::deflects, 1631, 1633, 0, bits({17}), bits({13})},
    {SaveKind::deflects, 1645, 1645, 0, bits({6}), bits({3})},
    {SaveKind::deflects, 1609, 1609, 0, bits({1}), bits({4}), false},
};

// What plays the ball beside the part that the clip means.
constexpr uint32_t neighbours(int32_t part) {
  switch (part) {
    case 1: case 3: return bits({2});
    case 2: return bits({1});
    case 4: case 6: return bits({5});
    case 5: return bits({4});
    case 12: return bits({14, 13});
    case 14: return bits({13});
    case 16: case 18: return bits({17});
    default: return 0;
  }
}
constexpr uint32_t forearm_of(int32_t part) { return part == 12 || part == 14 ? bits({13}) : part == 16 || part == 18 ? bits({17}) : 0u; }

// Whether the clip comes to `touch`, in seconds, `later` frames from now, or within so many frames before it. 0x1406EC430
bool comes(const SaveInTime& s, float touch, int32_t later) {
  const float at = touch + static_cast<float>(later) * s.step, slack = 0.05f / s.rate, now = s.seconds;
  if (!(at > s.step * 0.5f + now) || !(s.step * 1.5f + now >= at - slack)) return false;
  return !(at > s.step * 1.5f + now) || !(s.step * 2.5f + now >= at - slack);
}
bool comes_within(const SaveInTime& s, float touch, int32_t later, int32_t frames) {
  const float at = touch + static_cast<float>(later) * s.step, slack = 0.05f / s.rate, now = s.seconds;
  return (static_cast<float>(frames) + 1.5f) * s.step + now >= at && slack + at > -0.5f * s.step + now;
}

int32_t frames_before(const SaveInTime& s) {
  switch (s.clip) {
    case 1633: return 5;
    case 3670: return 4;
    case 1629: return 3;
    default: break;
  }
  if (s.kind == SaveKind::scoops_out) return 2;
  switch (s.clip) {
    case 1569: case 1596: case 1597: case 1598: case 1601: case 1627: case 1635: case 1687: case 1691: case 1692: case 1693: return 1;
    case 1632: return 3;
    default: return s.kind == SaveKind::deflects && s.late_block ? 2 : 1;
  }
}

// 0x14075FC60. `once_more`: also a few frames around the touch, not only just before it.
void take_in_time(const SaveInTime& s, bool once_more, BallParts& parts) {
  if (s.touch.own && s.touch.frame == s.frame) return;
  const auto touches = s.info.touches.of(s.clip);
  const float touch = touches.empty() ? 0.0f : static_cast<float>(touches.front().frame) / 30.0f;
  const int32_t part = s.part();
  const bool alone = s.kind == SaveKind::catches || s.late_block;
  if (comes(s, touch, 1)) parts.take_with(part_bit(part) | (alone ? 0u : neighbours(part)));
  if (once_more) {
    const bool now = s.kind == SaveKind::deflects && s.late_block && s.until == s.frame - s.began;
    // The original hands over the seconds of the touch as a number of frames, too, without what is behind the point: 0 but for the longest movements.
    if (comes_within(s, touch, static_cast<int32_t>(touch), frames_before(s)) || now) parts.take_with(part_bit(part) | (alone ? 0u : forearm_of(part)));
  }
  if (s.kind != SaveKind::snaps_under && s.touch.frame > s.touched && s.touch.frame >= s.began) parts = {};
}

constexpr bool played_away(int32_t touch_kind) { return touch_kind == 6 || touch_kind == 7 || (touch_kind >= 9 && touch_kind <= 14); }   // 0x140A6CE10

}  // namespace

bool parts_as_save_begins(const SaveBegins& s, BallParts& parts) {
  if (s.may_hold && s.kind != SaveKind::snaps_under) {
    parts.let_through(BallParts::kLegs | BallParts::kArms);
    if (s.wanted.reach != 0 || s.wanted.depth != 1 || s.ball_metres <= 1.0f || s.first_step == 1890 || s.first_step == 1901) {
      parts.let_through(BallParts::kTrunk);
      return true;
    }
    if (s.ball_kmh < 15.0f && s.ball_metres < 1.5f) parts.let_through(BallParts::kTrunk);
    if (s.clip == 1393) parts.let_through(part_bit(10));
    return true;
  }
  parts = {};
  if (s.penalty_shot) return false;
  for (const Through& t : kThroughs)
    if (t.kind == s.kind && s.clip >= t.first && s.clip <= t.last && (t.in_late_block || !s.late_block)) parts.let_through(t.always | (s.mirrored ? t.mirrored : t.plain));
  return false;
}

int32_t SaveInTime::part() const {
  const uint8_t of_clip = info.touches.at(clip).part;
  return mirrored ? anim::mirrored_part(of_clip) : of_clip;
}

void parts_in_time(const SaveInTime& s, BallParts& parts) {
  if (s.kind == SaveKind::punches) {   // with both fists: 0x140772BB0
    take_in_time(s, true, parts);
    if (parts.takes_with(kLeftHand) || parts.takes_with(kRightHand)) parts.take_with(bits({kLeftHand, kRightHand}));
    return;
  }
  if (s.kind != SaveKind::deflects) return take_in_time(s, true, parts);
  const bool played = s.touch.own && played_away(s.touch.kind);   // 0x140772040
  take_in_time(s, !played, parts);
  if (!played || s.touch.frame <= s.began) return;
  int32_t passes = frames_of(4, s.rate);
  if (s.late_block) passes = s.clip == 1646 || s.clip == 1649 ? 0 : is_hand(s.part()) ? frames_of(5, s.rate) : passes;
  const bool chest = (parts.through & part_bit(7)) != 0;
  if (s.frame - s.touch.frame >= passes || chest) parts = {};
  if (s.frame - s.touch.frame < passes) parts.let_through(BallParts::kLegs | BallParts::kArms);
}

bool near_enough(const SaveInTime& s, const BodyJoint& joint, const Vec3& ball) {
  const auto touches = s.info.touches.of(s.clip);
  if (touches.empty()) return false;
  const anim::Touch& touch = touches.front();
  const int32_t part = s.part();
  const float reach = !s.late_block && 0.5f / s.rate + s.seconds > static_cast<float>(touch.frame) / 30.0f ? 0.14129171f : 0.10868593f;   // 1.3 and 1 times the ball's radius
  const auto within = [&](const Vec3& spot) {
    const Vec3 off = joint.with(spot) - ball;
    return reach * reach > off.x * off.x + off.y * off.y + off.z * off.z;
  };
  if (within(0.01f * Vec3{touch.offset.x, touch.offset.y, s.mirrored ? -touch.offset.z : touch.offset.z})) return true;
  return is_hand(part) && s.kind != SaveKind::punches && within({0.2f, 0, part == kLeftHand ? 0.05f : -0.05f});
}

}  // namespace pes::match
