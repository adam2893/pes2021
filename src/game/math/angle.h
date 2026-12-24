// The game's own cheap sine and arctangent, used by match code next to the C runtime's functions.
// Source: PES2021.exe 1.01.00, 0x140A92C80 (sine) and 0x140A92D40 / 0x140A92DC0 (arctangent).
// fidelity: exact, NaN results compared as NaN and not by their bits. Criteria and results: docs/me/f1-math-criteria.md (F1-3).
#pragma once
#include <cmath>

#include "math/vector.h"

namespace pes::math {

// amplitude * sin(degrees), from a table with 512 steps per quarter turn and linear interpolation. Meant for -360 to 720 degrees: only one
// turn is added or taken off, and outside that range the result can be plus or minus the amplitude.
float table_sine(float degrees, float amplitude);

// The angle of (x, y) in radians, up to about 0.01 off. For x = 0 it is plus or minus a quarter turn, never 0.
float rough_atan2(float y, float x);

// The direction of v on the pitch in degrees, 0 to 360: 0 along z, 90 along x; 0 for a vector without horizontal part (0x14046F230).
float direction_degrees(const Vec3& v);

// Back into 0 to 360, for an angle at most one turn outside.
inline float wrapped_degrees(float degrees) {
  if (degrees < 0.0f) return degrees + 360.0f;
  return degrees >= 360.0f ? degrees - 360.0f : degrees;
}

// The short way from one direction to another, -180 to 180. Meant for two directions less than one turn and a half apart.
inline float turn(float from, float to) {
  const float d = to - from;
  if (std::fabs(d) <= 180.0f) return d;
  return d - (d >= 0.0f ? 1.0f : -1.0f) * 360.0f;
}

// The part of v on the pitch turned by `degrees`, the height unchanged (0x140591A10).
Vec3 turned(const Vec3& v, float degrees);

// The shortest rotation from one direction to the other (0x140A933C0).
Quaternion rotation_between(const Vec3& from, const Vec3& to);

}  // namespace pes::math
