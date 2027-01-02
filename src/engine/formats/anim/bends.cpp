#include "formats/anim/bends.h"

#include <cmath>
#include <numbers>

#include "math/crt_math.h"

namespace pes::anim {
namespace {

Rotation about(const Point& axis, float degrees) {
  const float half = degrees * std::numbers::pi_v<float> / 360.0f, s = math::crt_sin(half);
  return {s * axis.x, s * axis.y, s * axis.z, math::crt_cos(half)};
}

}  // namespace

Pose bent(Pose pose, const Skeleton& skeleton, const Bends& bends) {
  constexpr Point kBack{-1, 0, 0};
  constexpr float kFront = 0.0824f;                     // the spine's bones do not stand quite upright at rest
  constexpr Point kUp{0, 1, 0}, kAlong{0, 0.9966f, kFront};
  constexpr float kHandAside = 0.0087f;                 // nor the hands quite in line
  const auto turn = [&](size_t bone, const Point& axis, float degrees) {
    if (degrees != 0) pose.turns[bone] = after(about(axis, degrees), pose.turns[bone]);
  };
  const Rotation hips = pose.turns[0];
  turn(0, kBack, bends.hips_back);
  turn(0, kUp, bends.turned);
  if (bends.hips_back != 0 || bends.turned != 0) pose.turns[kPelvis] = after(after(inverse(pose.turns[0]), hips), pose.turns[kPelvis]);
  turn(kBelly, kBack, bends.belly_back), turn(kBelly, kAlong, bends.turned);
  turn(kChest, kBack, bends.chest_back), turn(kChest, kAlong, bends.turned);
  turn(kNeck, kBack, bends.neck_back), turn(kHead, kBack, bends.head_back);
  for (const bool left : {true, false}) {
    const Bends::Arm& arm = bends.arms[left ? 0 : 1];
    const size_t upper = (left ? kLeftCollar : kRightCollar) + 1, fore = upper + 1;
    const float side = left ? -1.0f : 1.0f;
    const Point bone = skeleton[fore].at, ahead{0, side, 0};  // the arms hang to the sides at rest
    const float length = std::sqrt(bone.x * bone.x + bone.z * bone.z);
    turn(fore + 1, {1, 0, side * kHandAside}, arm.hand.turned), turn(fore + 1, ahead, arm.hand.ahead), turn(fore + 1, {kHandAside, 0, -side}, arm.hand.up);
    turn(upper, {side * bone.x / length, 0, side * bone.z / length}, arm.turned);
    turn(upper, ahead, arm.ahead);
    turn(upper, {-bone.z / length, 0, bone.x / length}, arm.up);
    if (arm.closed == 0) continue;
    turn(fore, ahead, arm.closed);
    Rotation& elbow = pose.turns[fore];
    if (side * (elbow.w < 0 ? -elbow.y : elbow.y) < 0) elbow = {};
  }
  return pose;
}

}  // namespace pes::anim
