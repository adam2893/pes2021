// "Club Ranking" and "National Team Ranking" of a career as the original's pages list them. Read only, like ml/career_view.h.
// Evidence: FINDINGS 2026-12-31 (the pages of "Database").
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml::view {

struct RankedTeam {
  int place = 0;
  uint32_t team = 0;
  int league = -1;      // of a club: a regulation; -1: it plays in none, then `group` counts
  uint32_t group = 0;   // a text of the game: the part of the world, or the clubs without a league there
  bool own = false;     // the manager's
};
std::vector<RankedTeam> club_ranking(const World& w);
std::vector<RankedTeam> nation_ranking(const World& w);

}  // namespace pes::ml::view
