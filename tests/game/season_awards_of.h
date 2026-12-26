// A dump does not hold the season awards (they are runtime objects), but it holds the matches they were made from: the awards of every competition
// that is complete in it.
#pragma once
#include "ml/awards.h"
#include "ml/regulation_queries.h"

inline void add_season_awards(pes::ml::World& w, const pes::ml::CompetitionTables& t) {
  for (const auto& [reg, teams] : w.regs)
    if (pes::ml::gives_awards(t, reg) && pes::ml::regulation_complete(w, reg)) w.awards[reg] = pes::ml::season_awards(w, t, reg);
}
