#include "team/condition.h"
#include <algorithm>

namespace pes::team {

std::vector<int> update_team_condition(std::span<const ConditionInput> roster, competition::Xorshift128& rng) {
  std::vector<int> out;
  out.reserve(roster.size());
  int up = 0, down = 0;
  for (const auto& p : roster) {
    uint32_t r1 = rng.below(100);
    int level;
    if (((13.0 - (100 - p.stamina) * 0.1) + p.field28) * 3.0 <= (double)r1) {
      uint32_t r2 = rng.below(100), r3 = rng.below(100);
      uint32_t thr = (uint32_t)std::max(0, p.stamina - 20);
      if (r2 < 65) level = r3 < thr ? 3 : 1;
      else if (r3 < thr) { if (up < 3) { level = 4; ++up; } else level = 3; }
      else if (down > 2) level = 1;
      else { level = 0; ++down; }
    } else level = 2;
    out.push_back(level);
  }
  return out;
}

int recover_stamina(int stamina, int field27, int days) {
  return std::min(100, std::max(stamina, 30) + (std::max(field27, 60) / 15 + 1) * days);
}

int post_match_stamina(int stamina, int minutes, bool goalkeeper) {
  unsigned loss = (unsigned)((float)minutes * 0.3f);
  if (goalkeeper && loss != 0) loss = loss * 9 / 10;
  return (unsigned)stamina < loss ? 0 : stamina - (int)loss;
}

}  // namespace pes::team
