// Small things that the sources of the shape share.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "match/team_shape.h"

namespace pes::match::forming {

inline constexpr int kNoMan = kShapeMen;
constexpr size_t at(int32_t n) { return static_cast<size_t>(n); }
constexpr float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
// Up the pitch of `x` by more than `metres`. 0x140A4C720, 0x140A4C6E0
constexpr bool ahead_of(float x, float other, float metres, float up) { return up * other > (up * metres + x) * up; }

struct Keyed {
  int man;
  float key;
};
inline void sort_by_key(std::vector<Keyed>& men) {   // 0x140A79640
  std::stable_sort(men.begin(), men.end(), [](const Keyed& a, const Keyed& b) { return a.key < b.key; });
}

}  // namespace pes::match::forming
