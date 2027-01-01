// How high something is, counted in parts of the body: 0 at the feet, 1 below the knee... 12 above the reach of the head (0x142648668, 0x1406E69F0).
#pragma once

#include <array>
#include <cstdint>

#include "math/ramp.h"

namespace pes::match {

inline constexpr std::array<float, 12> kBodyHeights = {0.15f, 0.335f, 0.56f, 0.785f, 1.01f, 1.235f, 1.46f, 1.685f, 1.91f, 2.135f, 2.36f, 2.585f};

// `body`: height of the player / 180 cm.
inline int32_t body_part(float height, float body) {
  int32_t part = 0;
  while (part < static_cast<int32_t>(kBodyHeights.size()) && height > kBodyHeights[static_cast<size_t>(part)] * body) ++part;
  return part;
}

// How high a player reaches with his head in a jump, metres, `less` this. 0x140A6DE20
inline float jump_height(float height_cm, uint8_t jump, float less) {
  const float a = math::ramp_up(static_cast<float>(jump), 40.0f, 99.0f) * 100.0f * 0.434999943f / 100.0f, low = a + 1.935f, high = a + 2.335f;
  return ((high - low) * (math::ramp_up(height_cm, 150.0f, 210.0f) * 100.0f)) / 100.0f + low - less;
}

}  // namespace pes::match
