#include "competition/club_ranking.h"

#include <functional>

namespace pes::competition {

uint32_t club_strength(std::span<const uint8_t> player_values) {
  std::vector<uint8_t> v(player_values.begin(), player_values.end());
  const size_t n = std::min<size_t>(11, v.size());
  std::partial_sort(v.begin(), v.begin() + n, v.end(), std::greater<>());  // values only: order of equals is irrelevant
  uint32_t s = 0;
  for (size_t i = 0; i < n; ++i) s += v[i];
  return s;
}

std::vector<uint32_t> rank_clubs(std::vector<ClubStrength> clubs) {
  msvc_sort(clubs, [](const ClubStrength& a, const ClubStrength& b) { return a.strength > b.strength; });
  std::vector<uint32_t> out;
  out.reserve(clubs.size());
  for (const auto& c : clubs) out.push_back(c.handle);
  return out;
}

}  // namespace pes::competition
