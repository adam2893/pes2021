// The CPU agent's per-club plan (ComAgent_ClubPlan_Build): each squad player's place in the club (starter, cover, surplus, young), the
// starters' lowest rating per formation position and their average. The setup's FUN_140F32470 turns the plan's flags into the players'
// transfer-listed and loan-listed bits (Player +0x148 bits 17 and 18 = +0x14A bits 1 and 2).
// fidelity: exact on probe 65b's emulated setup (tests/game/scout_test.cpp: every CPU club's flags and the listing bits of every player).
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::scout {

// Flag bits of a plan entry (+0x1C), as FUN_140F5DF70 and FUN_140F5D030 set them.
enum PlanFlag : uint32_t {
  kAboveAverage = 0x02,  // rating >= the starters' average + 5
  kStarter = 0x04,       // in the formation's first 11 slots
  kCover = 0x08,         // within 5 of the weakest starter he could replace, or better
  kBelowCover = 0x10,    // 5 to 10 under that starter
  kYoungAbove = 0x20,    // under 20 with a rating over 0x40
  kYoung = 0x40,         // under 20 with a rating of 0x40 or less
  kSurplus = 0x80,       // more than 10 under; cleared when another bit is also set (flags > 0x80)
};

struct PlanEntry {
  uint32_t player = 0;     // player index
  uint8_t slot = 0xFF;     // formation slot holding his squad index (0..39), 0xFF none
  uint8_t rating = 0;      // Player_GetPositionRating at his registered position (code 0xD), condition level 2
  int reg_pos = 0;         // Player_GetField 0: registered position (0..12)
  int slot_pos = 13;       // plan entry +0x14: a starter's formation position, else the position he covers (FUN_140F5D030; 13 = none)
  int age = 0;             // Player_GetField 0x2D
  uint32_t flags = 0;
};

struct ClubPlan {
  uint32_t team = 0xFFFFFFFFu;     // handle
  uint8_t tier = 0;                // the club-ranking byte +0xE (the first entry's when the club has none: FUN_140DE2310 returns the table)
  std::array<uint8_t, 13> starters_at{};  // plan +0x188: starters per formation position
  std::array<uint8_t, 13> low{};          // plan +0x195: the lowest starter rating per formation position (0x6D = none)
  uint8_t average = 0;             // plan +0x1A2
  std::vector<PlanEntry> squad;    // plan +8, squad order
  // Plan +0x20: the starters (squad indices), by formation slot. shortcut: the order of the game's starter list (FUN_140F5E120) is read as the
  // slot order; only ties between equal values in the layer processes' scans depend on it.
  std::vector<uint32_t> starters;
  // FUN_140F5D7F0: indices into `squad` sorted by rating, highest first (the MSVC introsort, so equal ratings keep the game's order).
  std::vector<uint32_t> by_rating;
  // FUN_140F5D4F0: the 13 per-position lists (indices into `squad`, in by_rating order): a starter in the list of his formation position,
  // a non-starter (formation position 13) in the list of his registered position.
  std::array<std::vector<uint32_t>, 13> by_pos;
};

// The club's ranking byte as FUN_140DE2310 finds it: the byte of the entry holding the handle, else the table's first entry's.
int ranking_byte(const ml::World& w, uint32_t handle);

// ComAgent_ClubPlan_Build for team index `team`, from the current squad (the plan the agent would cache).
ClubPlan build_club_plan(const ml::World& w, const ml::MlTables& t, size_t team);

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
// its players' +0x148 (and +0x14A). Returns the number of players whose word changed.
size_t mark_listed_players(ml::World& w, const ml::MlTables& t);

}  // namespace pes::scout
