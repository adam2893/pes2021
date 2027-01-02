#include "formats/anim/limb.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "math/crt_math.h"

namespace pes::anim {
namespace {

constexpr size_t kLeftThigh = 2, kRightThigh = 5;  // shin and foot follow
constexpr Point kKnee{1, 0, 0}, kLeftElbow{0, -1, 0}, kRightElbow{0, 1, 0};  // the hinges, in the axes of both bones; a turn above 0 bends the limb as it can
constexpr float kFootSine = 0.509f, kFootCosine = 0.861f;  // the foot joint against the foot's bone, the same on both sides; from recorded joints

Point operator-(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Point operator*(float s, const Point& p) { return {s * p.x, s * p.y, s * p.z}; }
float dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Point cross(const Point& a, const Point& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(const Point& p) { return std::sqrt(dot(p, p)); }
Point unit(const Point& p) { return 1.0f / length(p) * p; }
Rotation about(const Point& axis, float radians) {
  const float s = math::crt_sin(0.5f * radians);
  return {s * axis.x, s * axis.y, s * axis.z, math::crt_cos(0.5f * radians)};
}
// The least turn that takes one direction to another.
Rotation between(const Point& a, const Point& b) {
  const Point axis = cross(a, b);
  const float w = 1.0f + dot(a, b), n = std::sqrt(dot(axis, axis) + w * w);
  return {axis.x / n, axis.y / n, axis.z / n, w / n};
}
Point on_bone(const Point& spot) { return {-spot.z, kFootCosine * spot.y - kFootSine * spot.x, kFootCosine * spot.x + kFootSine * spot.y}; }

// Two bones with a hinge between them, and what they end in.
struct Limb {
  size_t upper, lower, end;
  Point hinge;
  Rotation trunk;             // of the bone that the limb hangs on
  Joint root, middle, tip;    // the rotations are those of upper, lower and end
};
Limb limb_of(const Pose& pose, const Skeleton& skeleton, size_t upper, const Point& hinge) {
  const std::array<Joint, kBones> joints = joints_of(pose, skeleton);
  const int on = skeleton[upper].on;
  return {upper, upper + 1, upper + 2, hinge, on < 0 ? Rotation{} : joints[static_cast<size_t>(on)].turned, joints[upper], joints[upper + 1], joints[upper + 2]};
}
Limb leg_of(const Pose& pose, const Skeleton& skeleton, bool left) { return limb_of(pose, skeleton, left ? kLeftThigh : kRightThigh, kKnee); }
Limb arm_of(const Pose& pose, const Skeleton& skeleton, bool left) { return limb_of(pose, skeleton, (left ? kLeftCollar : kRightCollar) + 1, left ? kLeftElbow : kRightElbow); }

// Where the knee or elbow points: the clip's limb bends in the plane of this and the way to its end.
Point front_of(const Limb& limb) { return cross(limb.tip.at - limb.root.at, turned(limb.root.turned, limb.hinge)); }

// Turns both bones so that `lower`, from the hinge on, ends at `there`, seen from the root. An end that lies beside the limb is allowed; of the two ways to bend it,
// the one that a knee or elbow can (0x1415C0390, compared with the original on 700 cases: 0.2 mm in the middle case, 7.5 at most).
void bend(Pose& pose, const Skeleton& skeleton, const Limb& limb, const Point& lower, const Point& there, const Point& front) {
  const Point upper = skeleton[limb.lower].at, way = unit(there);
  const float upper_along = dot(limb.hinge, upper), lower_along = dot(limb.hinge, lower);
  const float with = dot(upper - upper_along * limb.hinge, lower - lower_along * limb.hinge), against = dot(upper, cross(limb.hinge, lower));
  const float needed = (dot(there, there) - dot(upper, upper) - dot(lower, lower)) / 2 - upper_along * lower_along;
  const Rotation middle = about(limb.hinge, math::crt_atan2(against, with) + math::crt_acos(std::clamp(needed / std::sqrt(with * with + against * against), -1.0f, 1.0f)));
  const Point end = unit(turned(limb.root.turned, sum(upper, turned(middle, lower)))), hinge = turned(limb.root.turned, limb.hinge), across = unit(cross(front, way));
  const Rotation least = between(end, way);
  const Point carried = turned(least, unit(hinge - dot(hinge, end) * end));
  const Rotation whole = after(about(way, math::crt_atan2(dot(cross(carried, across), way), dot(carried, across))), least);
  pose.turns[limb.upper] = after(inverse(limb.trunk), after(whole, limb.root.turned)), pose.turns[limb.lower] = middle;
}

// Brings the end of `lower`, from the hinge on, to `target`; `share`: how much of that shows. Beyond its reach the limb goes straight.
void lead(Pose& pose, const Skeleton& skeleton, const Limb& limb, const Point& lower, const Point& target, float share) {
  const Point way = target - limb.root.at;
  if (dot(way, way) <= 0) return;
  Pose led = pose;
  bend(led, skeleton, limb, lower, way, front_of(limb));
  led = mixed(pose, led, share);
  pose.turns[limb.upper] = led.turns[limb.upper], pose.turns[limb.lower] = led.turns[limb.lower];
}

}  // namespace

Point hip_of(const Pose& pose, const Skeleton& skeleton, bool left) { return leg_of(pose, skeleton, left).root.at; }

Point foot_point(const Pose& pose, const Skeleton& skeleton, bool left, const Point& spot) {
  const Joint ankle = leg_of(pose, skeleton, left).tip;
  return sum(ankle.at, turned(ankle.turned, on_bone(spot)));
}

void lead_foot(Pose& pose, const Skeleton& skeleton, bool left, const Point& target, const Point& spot, float share) {
  const Limb leg = leg_of(pose, skeleton, left);
  const Point lower = sum(skeleton[leg.end].at, turned(pose.turns[leg.end], on_bone(spot))), way = target - leg.root.at;
  // Not farther than with the knee as the bones are drawn (0x141B27F20): a leg never goes as straight as an arm does.
  const float far = length(way), most = length(sum(skeleton[leg.lower].at, lower));
  lead(pose, skeleton, leg, lower, far > most ? sum(leg.root.at, most / far * way) : target, share);
}

void lead_hand(Pose& pose, const Skeleton& skeleton, bool left, const Point& target, float share) {
  const Limb arm = arm_of(pose, skeleton, left);
  lead(pose, skeleton, arm, skeleton[arm.end].at, target, share);
}

void turn_pelvis(Pose& pose, const Skeleton& skeleton, float radians) {
  const std::array<Limb, 2> before{leg_of(pose, skeleton, true), leg_of(pose, skeleton, false)};
  const Rotation turn = about({0, 1, 0}, radians);
  pose.turns[kPelvis] = after(turn, pose.turns[kPelvis]);
  for (const bool left : {true, false}) {
    const Limb& was = before[left ? 0 : 1];
    const Limb now = leg_of(pose, skeleton, left);
    const Point front = front_of(was);
    const bool turns_too = left ? radians > 0 : radians < 0;
    bend(pose, skeleton, now, skeleton[now.end].at, was.tip.at - now.root.at, turns_too ? turned(turn, front) : front);
  }
}

void lean(Pose& pose, const Skeleton& skeleton, float degrees) {
  constexpr float kRadians = 0.017453292f, kLegStays = 0.19f, kLowers = 0.13f, kFullLean = 45.0f, kLowestAnkle = 0.10f;
  if (degrees == 0) return;
  const bool left = degrees <= 0;
  pose.turns[kPelvis] = after(about({0, 0, 1}, kRadians * degrees), pose.turns[kPelvis]);
  Rotation& thigh = pose.turns[left ? kLeftThigh : kRightThigh];
  thigh = after(about({0, 0, 1}, -kRadians * kLegStays * degrees), thigh);
  pose.hips.y -= kLowers * std::min(1.0f, degrees * degrees / (kFullLean * kFullLean));
  Point ankle = leg_of(pose, skeleton, left).tip.at;
  if (ankle.y >= kLowestAnkle) return;
  ankle.y = kLowestAnkle;
  lead_foot(pose, skeleton, left, ankle, {}, 1.0f);
}

void stand_wide(Pose& pose, const Skeleton& skeleton, const Point& hips, float apart, float share) {
  if (share <= 0) return;
  Pose wide = pose;
  wide.hips = sum(wide.hips, hips);
  for (const bool left : {true, false}) {
    const Point ankle = leg_of(pose, skeleton, left).tip.at;
    lead_foot(wide, skeleton, left, {ankle.x + (left ? apart : -apart), std::max(0.0f, ankle.y), ankle.z}, {}, 1.0f);
  }
  pose = mixed(pose, wide, share);
}

}  // namespace pes::anim
