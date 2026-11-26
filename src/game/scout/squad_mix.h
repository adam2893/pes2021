// The squad mix the setup's FUN_140F31EF0 writes into every agent club's team record (+0x64C..+0x657): the three most common player
// regions (Player +0x144) with their shares, and the age-band shares (Player_GetField 0x2D under 24, under 30, 30 or over), in percent
// of the squad count, truncated.
// fidelity: exact on probe 65b's emulated setup (tests/game/scout_test.cpp: 555 of 555 teams).
#pragma once
#include "ml/ml_day.h"

namespace pes::scout {

// One team's mix (FUN_140F31EF0's body): regions by count, the largest region id among equal counts first; a used region leaves the
// count map, so a squad of fewer regions leaves 0xFFFF with share 0.
void squad_mix(const ml::World& w, ml::Team& tm);

// FUN_140F31EF0: every agent club (club_plan.h agent_club) with a squad.
void build_squad_mixes(ml::World& w);

}  // namespace pes::scout
