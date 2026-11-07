#include "team/weekly_roll.h"

namespace pes::team {

std::vector<uint32_t> weekly_young_roll(std::span<const RollTeam> teams, std::span<const YoungRollRow> table,
                                        competition::Xorshift128& rng) {
  std::vector<uint32_t> hits;
  for (const RollTeam& t : teams) {
    if (t.skipped || t.user_club) continue;
    for (const RollPlayer& p : t.roster) {
      if (!p.available) continue;
      bool found = false;
      float pct = 0;
      for (const YoungRollRow& r : table) {
        if (r.age == p.age && r.in_xi == p.in_xi) { pct = r.percent; found = true; break; }
        if (r.age != p.age && p.age < 15) { pct = 0.2f; found = true; break; }
      }
      if (!found || pct < 0.01f) continue;
      if (pct >= 100.0f) { hits.push_back(p.id); continue; }
      const float q = 100.0f / pct * 100.0f;
      if (rng.below(uint32_t(int(q))) < 100) hits.push_back(p.id);
    }
  }
  return hits;
}

}  // namespace pes::team
