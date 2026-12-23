// Shared by the owner-objective condition classes (objectives_cycle.cpp, objectives_season.cpp); not for other modules.
#pragma once

#include <cstdint>

#include "ml/objectives_cycle.h"

namespace pes::ml::detail {

int block_kind(const ObjectiveContext& c);                         // OwnerObjective_NextMatch_GetRegulationKind (0x140ED6CE0)
bool kind_in_set(const ObjectiveContext& c, int kind);             // OwnerObjective_NextMatch_IsKindInSet (0x140ED77C0)
bool reg_period_in(const World& w, int reg, uint32_t mask);        // the regulation's period is one of the mask's bits
uint32_t owner_rating_rank(const ObjectiveContext& c, int reg);    // OwnerObjective_Cond_GetOwnerRatingRank (0x140ED6960)

// The classes of ids 1, 7, 38, 40, 46..54 and the season tasks 55..88 but for LeagueWin and SSCompeChamp.
void add_season_classes(ObjectiveClasses& c);

}  // namespace pes::ml::detail
