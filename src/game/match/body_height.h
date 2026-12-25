// How high something is, counted in parts of the body: 0 at the feet, 1 below the knee... 12 above the reach of the head (0x142648668, 0x1406E69F0).
#pragma once

#include <array>
#include <cstdint>

namespace pes::match {

inline constexpr std::array<float, 12> kBodyHeights = {0.15f, 0.335f, 0.56f, 0.785f, 1.01f, 1.235f, 1.46f, 1.685f, 1.91f, 2.135f, 2.36f, 2.585f};

// `body`: height of the player / 180 cm.
inline int32_t body_part(float height, float body) {
  int32_t part = 0;
  while (part < static_cast<int32_t>(kBodyHeights.size()) && height > kBodyHeights[static_cast<size_t>(part)] * body) ++part;
  return part;
}

}  // namespace pes::match
