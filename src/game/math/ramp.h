// The game's most common way to turn one number into a share of another: linear between two limits, flat outside.
#pragma once

namespace pes::math {

// 0 at `from`, 1 at `to`.
inline float ramp_up(float x, float from, float to) {
  if (x <= from) return 0.0f;
  if (x >= to) return 1.0f;
  return (x - from) / (to - from);
}
// 1 at `from`, 0 at `to`; not 1 - ramp_up, which rounds differently.
inline float ramp_down(float x, float from, float to) {
  if (x <= from) return 1.0f;
  if (x >= to) return 0.0f;
  return (x - to) / (from - to);
}

}  // namespace pes::math
