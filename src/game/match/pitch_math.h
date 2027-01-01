// Small sums that all kicks share. The order of the operations is the original's: results stay equal to the last bit.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

#include "math/angle.h"
#include "math/vector.h"

namespace pes::match {
using math::Vec3;

inline constexpr float kDegrees = 57.295776f;  // of a radian

inline float square(float v) { return v * v; }
inline Vec3 scaled(const Vec3& v, float s) { return {v.x * s, v.y * s, v.z * s}; }
inline Vec3 plus(const Vec3& a, float s, const Vec3& b) { return {a.x + b.x * s, a.y + b.y * s, a.z + b.z * s}; }

inline int32_t frames_of(float of_60, float rate) { return static_cast<int32_t>(rate * of_60 / 60.0f + 0.5f); }  // 0x141E532D0 in most of its uses

// Over the ground, without the height.
inline float level_squared(const Vec3& a, const Vec3& b) { return square(a.z - b.z) + square(a.x - b.x); }
inline float level(const Vec3& a, const Vec3& b) { return std::sqrt(level_squared(a, b)); }
inline float direction(const Vec3& from, const Vec3& to) { return math::direction_degrees(to - from); }
inline float angle(float a, float b) { return std::fabs(math::turn(math::wrapped_degrees(a), math::wrapped_degrees(b))); }
inline float against(float degrees) { return math::wrapped_degrees(degrees * -1.0f); }  // 0x140581CE0: the turn back
inline void go(Vec3& place, float heading, float metres) {
  place.x = math::table_sine(heading, metres) + place.x;
  place.z = math::table_sine(heading + 90.0f, metres) + place.z;
}

// Where the lines a-b and c-d meet, seen from above, as a share of the way from a to b. Nothing when they run side by side.
inline std::optional<float> meeting(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  const float across = (b.x - a.x) * (d.z - c.z) - (d.x - c.x) * (b.z - a.z);
  if (!(std::fabs(across) >= 0.00000011920929f)) return {};
  return ((d.z - c.z) * (c.x - a.x) - (d.x - c.x) * (c.z - a.z)) / across;
}
// The point of the way from a to b, seen from above, that is nearest to c. Nothing when c is not beside it. 0x140A90FD0
inline std::optional<Vec3> beside(const Vec3& a, const Vec3& b, const Vec3& c) {
  const float x = b.x - a.x, z = b.z - a.z, squared = z * z + x * x;
  if (squared < 0.00000011920929f) return {};
  const float share = ((x * c.x + z * c.z) - (x * a.x + z * a.z)) / squared;
  if (share < 0.0f || share > 1.0f) return {};
  return Vec3{x * share + a.x, std::max(0.0f, (b.y - a.y) * share + a.y), z * share + a.z};
}
// The two ways a-b and c-d cross, seen from above. Touching does not count.
inline bool cross(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  if (!(((d.z - a.z) * (a.x - b.x) + (a.x - d.x) * (a.z - b.z)) * ((c.z - a.z) * (a.x - b.x) + (a.x - c.x) * (a.z - b.z)) < 0.0f)) return false;
  if (!(((c.x - b.x) * (c.z - d.z) + (b.z - c.z) * (c.x - d.x)) * ((c.x - a.x) * (c.z - d.z) + (a.z - c.z) * (c.x - d.x)) < 0.0f)) return false;
  return meeting(a, b, c, d).has_value();
}

// 0 up to `from`, 1 from `to` on, and evenly in between.
inline float ramp(float v, float from, float to) { return v <= from ? 0.0f : v >= to ? 1.0f : (v - from) / (to - from); }
// Rounded once, as the library of the original does.
inline float power(float v, float by) { return static_cast<float>(std::pow(static_cast<double>(v), static_cast<double>(by))); }
// The way from a to b, as far along as the foot of c; also beyond its ends. Nothing when a is b. 0x140A91120
inline std::optional<float> foot_share(const Vec3& a, const Vec3& b, const Vec3& c) {
  const float x = b.x - a.x, z = b.z - a.z, squared = z * z + x * x;
  if (squared < 0.00000011920929f) return {};
  return (((x * c.x + c.y * 0.0f) + z * c.z) - ((x * a.x + 0.0f) + z * a.z)) / squared;
}

// The two points where a way from there touches the circle; seen from the middle of it, the first is on the side of the smaller angle. Nothing from inside. 0x140A902D0
inline std::optional<std::array<Vec3, 2>> tangents(const Vec3& from, const Vec3& centre, float radius) {
  const float far = level(from, centre);
  if (radius > far) return {};
  if (far == radius) return std::array{from, from};
  const float half = math::rough_atan2(std::sqrt(far * far - radius * radius), radius) * kDegrees, there = direction(centre, from);
  std::array<Vec3, 2> touches{centre, centre};
  go(touches[0], math::wrapped_degrees(there - half), radius);
  go(touches[1], math::wrapped_degrees(there + half), radius);
  return touches;
}

inline float between(float at_0, float at_1, float percent) { return ((at_1 - at_0) * percent) / 100.0f + at_0; }
inline float per_frame(float kmh, float rate) { return kmh * 1000.0f / (rate * 3600.0f); }
// The level part of a velocity as the record of a touch keeps it: in sixteenths of a metre per second. 0x140A6CC80, 0x140A6CBD0
inline Vec3 as_recorded(const Vec3& velocity) {
  const auto kept = [](float v) { return static_cast<float>(static_cast<int32_t>(std::clamp(v * 16.0f, -32768.0f, 32767.0f))) * 0.0625f; };
  return {kept(velocity.x), 0.0f, kept(velocity.z)};
}
inline float kmh_from(float per_frame, float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f * per_frame; }

// Kinds of gait: 2 starts, 3 runs, 4 runs with the ball (names probable), 0 an action that has none.
inline constexpr int32_t kGaitStands = 1, kGaitSlows = 5;
constexpr bool gait_stands(int32_t gait) { return gait == kGaitStands || gait == kGaitSlows; }
// The step the others count on, metres in a frame: of somebody who stands, or slows down and hardly moves, a small one the way he faces. 0x140A6C6D0
inline Vec3 expected_step(const Vec3& step, float facing, int32_t gait, float rate) {
  const float least = 0.69444442f / rate;
  if (gait != kGaitStands && (gait != kGaitSlows || square(least) <= square(step.z) + square(step.x))) return step;
  return {math::table_sine(facing, least), 0.0f, math::table_sine(facing + 90.0f, least)};
}
// His step, but none of such a one. 0x140A6C990
inline Vec3 step_if_moves(const Vec3& step, int32_t gait, float rate) {
  const bool stands = gait == kGaitStands || (gait == kGaitSlows && square(0.69444442f / rate) > square(step.z) + square(step.x));
  return stands ? Vec3{} : step;
}

}  // namespace pes::match
