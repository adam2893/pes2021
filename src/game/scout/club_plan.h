// The CPU agent's per-club plan (ComAgent_ClubPlan_Build): each squad player's place in the club (starter, cover, surplus, young), the
// starters' lowest rating per formation position and their average. The setup's FUN_140F32470 turns the plan's flags into the players'
// transfer-listed and loan-listed bits (Player +0x148 bits 17 and 18 = +0x14A bits 1 and 2).
// fidelity: exact on probe 65b's emulated setup (tests/game/scout_test.cpp: every CPU club's flags and the listing bits of every player).
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"
#include "scout/club_plan_types.h"

namespace pes::scout {

// The club's ranking byte as FUN_140DE2310 finds it: the byte of the entry holding the handle, else the table's first entry's.
int ranking_byte(const ml::World& w, uint32_t handle);

// ComAgent_ClubPlan_Build for team index `team`, from the current squad. `age_step` is added to every age (the 1 January step ages the players
// before the agents run, while the World still holds the old ages).
ClubPlan build_club_plan(const ml::World& w, const ml::MlTables& t, size_t team, int age_step = 0);

// ComAgent_ClubPlan_RebuildOnChange (0x140F2B670): the plan the agent works with. It is kept (World::agents.plans) and built again only when
// the club's squad count or the sum of its ids differs from the plan's (0x140F5DA70), so its ratings, ages, line-up and tier can be weeks
// old: a player reset to a youth on 1 January keeps his id and stays the retired starter in the plan. With the agents' search off (index
// not built) the plan is always built from today's squad, as the default transfer model has it.
// probable: decompile; probe 73's results of 18 to 27 July 2022 (54 clubs with an unchanged squad: 3 fit only the 1 July plan, none only a new one).
ClubPlan agent_club_plan(ml::World& w, const ml::MlTables& t, size_t team, int age_step = 0);
// The same plan for readers of a const World. shortcut: a plan built here is not kept, so a squad change first seen by such a reader dates
// the kept plan from the next agent_club_plan call; matters only if a rating or age changes in between.
ClubPlan club_plan(const ml::World& w, const ml::MlTables& t, size_t team);

// FUN_140F32470's mapping: Player +0x148 bit 17 when flags & 0xD0; bit 18 when flags & 0x50 or both 0x20 and 0x08.
uint32_t listing_bits(uint32_t flags);

// ComAgent_PlanFlagsOfPlayer (0x140EE1AC0): the flags of the player's entry in the plan (a squad member), else FUN_140F5D270's flags for
// a player the plan does not hold (rated against the plan's average and per-position lows; read 2026-12-01). 0 for a plan without a team.
uint32_t plan_flags_of(const ml::World& w, const ml::MlTables& t, const ClubPlan& plan, uint32_t player);
// ComAgent_PlanFlagWeights (0x1427F88D0, .rdata) summed over the set bits 0..7 of a plan-flag word: {0, 30, 20, 10, -10, 10, -20, -30}.
// The renewal score's 0x140F7CC70 term and ComAgent_PlanFlagWeightTerm (0x140F7CB50, x 3) use these weights.
int plan_flag_weight(uint32_t flags);
// ComAgent_ClubPlan_TierOf (0x140EE1C40): the lowest set bit among bits 1..7 of plan_flags_of, 0 when none or the plan has no team.
int tier_of(const ml::World& w, const ml::MlTables& t, const ClubPlan& plan, uint32_t player);

// The clubs the agent plans for and searches (FUN_140F32470, FUN_140F31EF0, FUN_140F9AB20 share these tests): a valid handle, a club
// (+0x420 bits 26..28 clear) and not team ids 0x136B or 0x1409.
bool agent_club(const ml::Team& tm);

// FUN_140F32470: for every agent club with a squad that the user does not control (+0x41D != 0), the plan's listing bits are OR-ed into
// its players' +0x148 (and +0x14A), and the agent keeps the plans. Returns the number of players whose word changed.
size_t mark_listed_players(ml::World& w, const ml::MlTables& t);

}  // namespace pes::scout
