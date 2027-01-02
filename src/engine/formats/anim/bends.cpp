#include "formats/anim/bends.h"

#include <cmath>

#include "math/crt_math.h"

// Operations and their order are those of 0x141B17960 with 0x1423AB590, so that the rounding is the same.
namespace pes::anim {
namespace {

constexpr float kRadians = 0.017453292f;  // of a degree

// An axis of a bone, along it (x) or across, as it lies in the body at rest.
Point at_rest(const Rotation& q, const Point& v) {
  const Point t{(q.w * v.x + v.z * q.y) - v.y * q.z, (q.w * v.y + v.x * q.z) - v.z * q.x, (q.w * v.z + v.y * q.x) - v.x * q.y};
  const float along = (q.y * v.y + q.x * v.x) + q.z * v.z;
  return {((along * q.x + t.x * q.w) + t.z * q.y) - t.y * q.z, ((along * q.y + t.y * q.w) + t.x * q.z) - t.z * q.x, ((along * q.z + t.z * q.w) + t.y * q.x) - t.x * q.y};
}

Rotation about(const Point& axis, float degrees) {
  const float half = degrees * kRadians * 0.5f, s = math::crt_sin(half);
  return {s * axis.x, s * axis.y, s * axis.z, math::crt_cos(half)};
}

// First b, then a.
Rotation joined(const Rotation& a, const Rotation& b) {
  return {((b.w * a.x + a.w * b.x) + a.y * b.z) - a.z * b.y, ((b.w * a.y + a.w * b.y) + a.z * b.x) - a.x * b.z, ((b.w * a.z + a.w * b.z) + a.x * b.y) - a.y * b.x,
          (a.w * b.w - a.z * b.z) - (a.x * b.x + a.y * b.y)};
}

Rotation unit(const Rotation& r) {
  if (r.x == 0 && r.y == 0 && r.z == 0 && r.w == 0) return {};
  const float square = ((r.w * r.w + r.z * r.z) + r.y * r.y) + r.x * r.x, rough = 1.0f / std::sqrt(square), by = (3.0f - (square * rough) * rough) * (0.5f * rough);
  return {by * r.x, by * r.y, by * r.z, by * r.w};
}

}  // namespace

Pose bent(Pose pose, const RestTurns& rest, const Bends& bends) {
  constexpr Point kAlong{1, 0, 0}, kAgainst{-1, 0, 0}, kUp{0, 1, 0}, kDown{0, -1, 0}, kAcross{0, 0, 1};  // in the bone's own axes
  const auto hips = [&](const Point& axis, float degrees) {
    if (degrees == 0) return;
    const Rotation before = pose.turns[0];
    pose.turns[0] = joined(about(at_rest(rest[0], axis), degrees), before);
    pose.turns[kPelvis] = joined(joined(inverse(pose.turns[0]), before), pose.turns[kPelvis]);  // the legs stay
  };
  const auto turn = [&](size_t bone, const Point& axis, float degrees) {
    if (degrees != 0) pose.turns[bone] = unit(joined(about(at_rest(rest[bone], axis), degrees), pose.turns[bone]));
  };
  const auto arm = [&](size_t bone, const Point& axis, float degrees) {
    if (degrees != 0) pose.turns[bone] = joined(about(at_rest(rest[bone], axis), degrees), pose.turns[bone]);
  };
  hips(kAgainst, bends.hips_back), hips(kUp, bends.turned);
  turn(kBelly, kAcross, bends.belly_back), turn(kBelly, kAlong, bends.turned);
  turn(kChest, kAcross, bends.chest_back), turn(kChest, kAlong, bends.turned);
  for (const bool left : {true, false}) {
    const Bends::Arm& his = bends.arms[left ? 0 : 1];
    const size_t upper = (left ? kLeftCollar : kRightCollar) + 1, fore = upper + 1, hand = fore + 1;
    turn(hand, left ? kAlong : kAgainst, his.hand.turned), turn(hand, kAcross, his.hand.ahead), turn(hand, left ? kUp : kDown, his.hand.up);
    if (his.closed != 0) {
      arm(fore, kAcross, his.closed);
      Rotation& elbow = pose.turns[fore];
      if (elbow.w < 0) elbow = {-elbow.x, -elbow.y, -elbow.z, -elbow.w};
      if (left ? elbow.y > 0 : elbow.y < 0) elbow = {};  // it does not open beyond the straight arm
    }
    arm(upper, left ? kAgainst : kAlong, his.turned), arm(upper, kAcross, his.ahead), arm(upper, left ? kUp : kDown, his.up);
  }
  turn(kNeck, kAcross, bends.neck_back), turn(kHead, kAcross, bends.head_back);
  return pose;
}

}  // namespace pes::anim
