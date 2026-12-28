#include "formats/anim/leg.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace pes::anim {
namespace {

constexpr size_t kPelvis = 1, kLeftThigh = 2, kRightThigh = 5;  // shin and foot follow
constexpr Point kHinge{1, 0, 0};  // of either knee, in the axes of thigh and shin
constexpr float kFootSine = 0.509f, kFootCosine = 0.861f;  // the foot joint against the foot's bone, the same on both sides; from recorded joints

Point operator-(const Point& a, const Point& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
Point operator*(float s, const Point& p) { return {s * p.x, s * p.y, s * p.z}; }
float dot(const Point& a, const Point& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
Point cross(const Point& a, const Point& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
float length(const Point& p) { return std::sqrt(dot(p, p)); }
Point unit(const Point& p) { return 1.0f / length(p) * p; }
Rotation about(const Point& axis, float radians) {
  const float s = std::sin(0.5f * radians);
  return {s * axis.x, s * axis.y, s * axis.z, std::cos(0.5f * radians)};
}
// The least turn that takes one direction to another.
Rotation between(const Point& a, const Point& b) {
  const Point axis = cross(a, b);
  const float w = 1.0f + dot(a, b), n = std::sqrt(dot(axis, axis) + w * w);
  return {axis.x / n, axis.y / n, axis.z / n, w / n};
}
Point on_bone(const Point& spot) { return {-spot.z, kFootCosine * spot.y - kFootSine * spot.x, kFootCosine * spot.x + kFootSine * spot.y}; }

struct Leg {
  size_t thigh, shin, foot;
  Rotation trunk;             // of the bone that the leg hangs on
  Joint hip, knee, ankle;     // the rotations are those of thigh, shin and foot
};
Leg leg_of(const Pose& pose, const Skeleton& skeleton, bool left) {
  const size_t thigh = left ? kLeftThigh : kRightThigh;
  Leg leg{thigh, thigh + 1, thigh + 2, {}, {}, {}, {}};
  const auto joint = [&](const Joint& on, size_t bone) { return Joint{sum(on.at, turned(on.turned, skeleton[bone].at)), after(on.turned, pose.turns[bone])}; };
  const Joint hips{sum(skeleton[0].at, pose.hips), pose.turns[0]}, pelvis = joint(hips, kPelvis);
  leg.trunk = pelvis.turned;
  leg.hip = joint(pelvis, leg.thigh), leg.knee = joint(leg.hip, leg.shin), leg.ankle = joint(leg.knee, leg.foot);
  return leg;
}

// Where the knee points: the clip's leg bends in the plane of this and the way to the ankle.
Point front_of(const Leg& leg) { return cross(leg.ankle.at - leg.hip.at, turned(leg.hip.turned, kHinge)); }

// Turns thigh and shin so that `shin`, from the knee on, ends at `there`, seen from the hip. The knee is a hinge, also for an end that lies beside the leg; of
// the two ways to bend it, the one that a knee can (0x1415C0390, compared with the original on 700 cases: 0.2 mm in the middle case, 7.5 at most).
void bend(Pose& pose, const Skeleton& skeleton, const Leg& leg, const Point& shin, const Point& there, const Point& front) {
  const Point thigh = skeleton[leg.shin].at, way = unit(there);
  const float with = thigh.y * shin.y + thigh.z * shin.z, against = thigh.z * shin.y - thigh.y * shin.z;
  const float needed = (dot(there, there) - dot(thigh, thigh) - dot(shin, shin)) / 2 - thigh.x * shin.x;
  const Rotation knee = about(kHinge, std::atan2(against, with) + std::acos(std::clamp(needed / std::hypot(with, against), -1.0f, 1.0f)));
  const Point end = unit(turned(leg.hip.turned, sum(thigh, turned(knee, shin)))), hinge = turned(leg.hip.turned, kHinge), across = unit(cross(front, way));
  const Rotation least = between(end, way);
  const Point carried = turned(least, unit(hinge - dot(hinge, end) * end));
  const Rotation whole = after(about(way, std::atan2(dot(cross(carried, across), way), dot(carried, across))), least);
  pose.turns[leg.thigh] = after(inverse(leg.trunk), after(whole, leg.hip.turned)), pose.turns[leg.shin] = knee;
}

}  // namespace

Point hip_of(const Pose& pose, const Skeleton& skeleton, bool left) { return leg_of(pose, skeleton, left).hip.at; }

Point foot_point(const Pose& pose, const Skeleton& skeleton, bool left, const Point& spot) {
  const Joint ankle = leg_of(pose, skeleton, left).ankle;
  return sum(ankle.at, turned(ankle.turned, on_bone(spot)));
}

void lead_foot(Pose& pose, const Skeleton& skeleton, bool left, const Point& target, const Point& spot, float share) {
  const Leg leg = leg_of(pose, skeleton, left);
  const Point shin = sum(skeleton[leg.foot].at, turned(pose.turns[leg.foot], on_bone(spot)));  // from the knee on to the spot
  const Point way = target - leg.hip.at;
  const float far = length(way), most = length(sum(skeleton[leg.shin].at, shin));  // with the leg straight
  if (far <= 0) return;
  Pose led = pose;
  bend(led, skeleton, leg, shin, std::min(1.0f, most / far) * way, front_of(leg));
  led = mixed(pose, led, share);
  pose.turns[leg.thigh] = led.turns[leg.thigh], pose.turns[leg.shin] = led.turns[leg.shin];
}

void turn_pelvis(Pose& pose, const Skeleton& skeleton, float radians) {
  const std::array<Leg, 2> before{leg_of(pose, skeleton, true), leg_of(pose, skeleton, false)};
  const Rotation turn = about({0, 1, 0}, radians);
  pose.turns[kPelvis] = after(turn, pose.turns[kPelvis]);
  for (const bool left : {true, false}) {
    const Leg& was = before[left ? 0 : 1];
    const Leg now = leg_of(pose, skeleton, left);
    const Point front = front_of(was);
    const bool turns_too = left ? radians > 0 : radians < 0;
    bend(pose, skeleton, now, skeleton[now.foot].at, was.ankle.at - now.hip.at, turns_too ? turned(turn, front) : front);
  }
}

}  // namespace pes::anim
