// Shared by the owner-objective condition classes (objectives_cycle.cpp, objectives_season.cpp) and the story scenes (scene_tests.cpp); not for
// other modules.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <optional>

#include "ml/objectives_cycle.h"

namespace pes::ml::detail {

int block_kind(const ObjectiveContext& c);                         // OwnerObjective_NextMatch_GetRegulationKind (0x140ED6CE0)
bool kind_in_set(const ObjectiveContext& c, int kind);             // OwnerObjective_NextMatch_IsKindInSet (0x140ED77C0)
bool reg_period_in(const World& w, int reg, uint32_t mask);        // the regulation's period is one of the mask's bits
uint32_t owner_rating_rank(const ObjectiveContext& c, int reg);    // OwnerObjective_Cond_GetOwnerRatingRank (0x140ED6960)

// objectives_season.cpp: the club's league (0xFFFF when none), a regulation of its country by period (0xFFFF when none), whether a live list holds
// the club, its competition category, its league's confederation group, its table position (0 when it is not in it) and whether it is still in a cup.
int league_of(const ObjectiveContext& c);
int country_regulation(const World& w, int reg, int period);
bool lists_club(const ObjectiveContext& c, int reg);
bool in_category(const ObjectiveContext& c, std::initializer_list<int> kinds);
int confederation(const ObjectiveContext& c);
uint32_t position_of(const ObjectiveContext& c, int reg);
std::optional<bool> alive_in_cup(const ObjectiveContext& c, int reg);

// The classes of ids 1, 7, 38, 40, 46..54 and the season tasks 55..88 but for LeagueWin and SSCompeChamp.
void add_season_classes(ObjectiveClasses& c);

}  // namespace pes::ml::detail
