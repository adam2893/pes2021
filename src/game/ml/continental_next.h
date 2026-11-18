// Next season's Libertadores (regs 8 and 9) and AFC Champions League (reg 15) entrant lists, as the Master League
// builds them when the calendar events 0x39 (Libertadores) and 0x3A (AFC) fire (FUN_141365FB0 -> FUN_141355C90 types
// 3 and 4; FUN_141363280 type 7). Written from the ordinary code and checked against probe 45 (tests/game/
// ml_continental_next_test.cpp). Plain data in, plain data out; the draws and records are in ml_day.cpp.
//
// Rule (probable: one capture of each list; the read code is a deep helper tree, only its inputs and outputs were
// matched):
//  * Slot rows (MlTables::qual_slots, game table) for the target, in table order. Position 0 = the cup winner of the
//    source regulation; position 13 + n = place n + 1 of its league. A club already taken (earlier row, or a higher
//    target) is replaced by the next place of the same league. A league that has played less than half of its matches
//    contributes its live team list in stored order instead of a table (Argentina in December).
//  * Regulation 9 (Libertadores groups, 28 clubs): the Libertadores holder first, then the slot picks (target 9), then
//    the pool (entry key 73) with at most two clubs per association key, in three tiers (members of entry key 26, then 28, then the rest, each by club rank; FUN_141352830). Regulation 8 (playoff, 8
//    clubs): the slot picks of target 8 after target 9 took its clubs. Picks are ordered by their source league's
//    cluster (lowest regulation id of the same area), which reproduces reg 8's captured order.
//  * Regulation 15 (AFC groups, 32 clubs): slot picks (target 15), split into a west half (the fictional Asian league,
//    area 24) and an east half; each half is the picks by club rank, then the pool (entry key 30) of its side by club
//    rank up to 16 clubs. West = Iran, Iraq, Qatar, Saudi Arabia, UAE, Uzbekistan (guess for the side of unseen
//    countries).
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

struct LibertadoresNext {
  std::vector<uint32_t> groups;   // reg 9's stored list (28), before the playoff winners join it
  std::vector<uint32_t> playoff;  // reg 8's list (8) as DrawByRegulation receives it
};
LibertadoresNext next_libertadores(const World& w, const MlTables& t);
std::vector<uint32_t> next_afc(const World& w, const MlTables& t);
// The clubs the slot table sends to `target` (picks_for: cup winners and league places), ordered by the cluster of their source
// regulation like reg 8's playoff list. `taken` is shared between targets (the CL, CL qualifiers and EL of the 1 July build).
// A taken club's row is resolved as the game does (FINDINGS 2026-11-18, read): a cup winner's row takes the cup's runner-up when
// that club is free, otherwise the row adds one to its country's count, which the next free places of the country's league
// fill after the country's rows. Rows of a regulation whose area has no league (the CL and EL holders) are not slot rows.
// `orders`: final orders of leagues that have no records of their own (the aggregate twins), by regulation id.
// `trace` (diagnostic, optional): one row per slot row of the target as the resolution met it, empty slots with the reason.
struct SlotTrace {
  int target = 0, src = 0, pos = 0;  // slot row: target list, source regulation, position (0 cup winner, 13 + n league place n + 1)
  uint32_t club = 0xFFFFFFFFu;       // the club that fills it, or the invalid handle when empty
  const char* why = "";
};
std::vector<uint32_t> slot_qualifiers(const World& w, const MlTables& t, int target, const std::map<int, std::vector<uint32_t>>* orders,
                                      std::set<uint32_t>& taken, std::vector<SlotTrace>* trace = nullptr);
// An entry-key list as handles, best club rank first (key 69 holds the small associations' clubs the CL takes after the slots).
std::vector<uint32_t> entry_pool(const World& w, int key);

}  // namespace pes::ml
