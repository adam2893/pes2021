// Small sums that all kicks share. The order of the operations is the original's: results stay equal to the last bit.
#pragma once

#include <cmath>

#include "math/angle.h"
#include "math/vector.h"

namespace pes::match {
using math::Vec3;

inline constexpr float kDegrees = 57.295776f;  // of a radian

inline float square(float v) { return v * v; }
inline Vec3 scaled(const Vec3& v, float s) { return {v.x * s, v.y * s, v.z * s}; }
inline Vec3 plus(const Vec3& a, float s, const Vec3& b) { return {a.x + b.x * s, a.y + b.y * s, a.z + b.z * s}; }

// Over the ground, without the height.
inline float level_squared(const Vec3& a, const Vec3& b) { return square(a.z - b.z) + square(a.x - b.x); }
inline float level(const Vec3& a, const Vec3& b) { return std::sqrt(level_squared(a, b)); }
inline float direction(const Vec3& from, const Vec3& to) { return math::direction_degrees(to - from); }
inline float angle(float a, float b) { return std::fabs(math::turn(math::wrapped_degrees(a), math::wrapped_degrees(b))); }
inline void go(Vec3& place, float heading, float metres) {
  place.x = math::table_sine(heading, metres) + place.x;
  place.z = math::table_sine(heading + 90.0f, metres) + place.z;
}

inline float between(float at_0, float at_1, float percent) { return ((at_1 - at_0) * percent) / 100.0f + at_0; }
inline float per_frame(float kmh, float rate) { return kmh * 1000.0f / (rate * 3600.0f); }
inline float kmh_from(float per_frame, float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f * per_frame; }

}  // namespace pes::match
