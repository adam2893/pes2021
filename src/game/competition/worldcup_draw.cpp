#include "competition/worldcup_draw.h"

#include <algorithm>

namespace pes::competition {

std::vector<uint32_t> draw_world_cup(std::span<const uint32_t> entrants, const std::array<std::vector<uint32_t>, 5>& confed,
                                     const std::function<uint32_t(uint32_t)>& rank, Xorshift128& rng) {
  std::array<std::vector<uint32_t>, 5> by;
  for (uint32_t t : entrants)
    for (size_t c = 0; c < 5; ++c)
      if (std::find(confed[c].begin(), confed[c].end(), t) != confed[c].end()) { by[c].push_back(t); break; }
  // Competition_TeamList_SortByNationRank on the first list only: for i < j swap when rank(j) < rank(i).
  for (size_t i = 0; i < by[0].size(); ++i)
    for (size_t j = i + 1; j < by[0].size(); ++j)
      if (rank(by[0][j]) < rank(by[0][i])) std::swap(by[0][i], by[0][j]);
  std::array<std::vector<uint32_t>, 4> pot;
  for (size_t c = 0; c < 5; ++c)
    for (uint32_t t : by[c]) {
      if (c == 0) pot[pot[0].size() < entrants.size() / 4 ? 0 : 1].push_back(t);
      else pot[c <= 2 ? 2 : 3].push_back(t);
    }
  for (auto& p : pot) shuffle_teams(p, rng);
  std::vector<uint32_t> out;
  const size_t n = pot[0].size();
  if (pot[1].size() == n && pot[2].size() == n && pot[3].size() == n) {
    for (size_t i = 0; i < n; ++i)
      for (auto& p : pot) out.push_back(p[i]);
  } else {
    // Unequal pots: round-robin from the back of each pot.
    for (bool any = true; any;) {
      any = false;
      for (auto& p : pot)
        if (!p.empty()) { out.push_back(p.back()); p.pop_back(); any = true; }
    }
  }
  return out;
}

}  // namespace pes::competition
