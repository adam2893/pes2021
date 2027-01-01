// Numbers that go with the level at which the computer plays, one for each hundred of it. Source: PES2021.exe 1.01.00, the table 0x142645A40 with its readers 0x140A603C0 and 0x140A604D0.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace pes::match {

using LevelRow = std::array<float, 7>;

// 0x140A603C0
inline float by_level(const LevelRow& row, int32_t level) {
  const int32_t tier = level / 100, rest = level - 100 * tier;
  if (tier >= 6) return row[6];
  if (tier <= 0) return row[0];
  const float low = row[static_cast<size_t>(tier)], high = row[static_cast<size_t>(tier + 1)];
  return rest == 0 ? low : ((high - low) * (static_cast<float>(rest) / 100.0f * 100.0f)) / 100.0f + low;
}

}  // namespace pes::match
