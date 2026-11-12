// World Cup group draw (reg 34). Port of Competition_WorldCup_Draw (confidence probable, read 2026-11-09; address in
// db/seeds): the 32 entrants are split by confederation (the child groups of regs 36, 39, 40, 37, 38, in that order);
// the first confederation (Europe) is sorted by the national ranking, its top quarter is pot 0 and the rest pot 1; the 2nd and
// 3rd confederations form pot 2 and the 4th and 5th pot 3 (each in entrant order); every pot is shuffled
// (shuffle_teams) in pot order, and the groups are the pots dealt across: P0[i], P1[i], P2[i], P3[i].
// fidelity: exact on two captures (probe 43 and 44, reg 34): from the logged generator state of the day before, 485,348 and
// 484,954 steps on (the only offsets of ~485,000 that fit), the four shuffles give the game's 32-club order
// (tests/game/ml_consistency_test, wc_order).
// shortcut: the game sorts by team rating (Competition_TeamList_SortByValueDesc) instead of the nation ranking when the
// game kind is neither 9 nor 10; the Master League is 9 or 10, so only the ranking sort is ported.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "competition/league_order.h"

namespace pes::competition {

// `entrants`: the drawn teams in input order. `confed`: the team lists of the 5 confederations in the order
// 36, 39, 40, 37, 38 (an entrant belongs to the first list that holds it). `rank`: the national ranking position
// (edit+0x167348C), 0xFFFFFFFF for a team without a record; the first list is exchange-sorted, best (smallest) first.
// Returns the entrants in group order (4 per group). Pot sizes that differ make the game drain the pots from
// their ends instead (ported).
std::vector<uint32_t> draw_world_cup(std::span<const uint32_t> entrants, const std::array<std::vector<uint32_t>, 5>& confed,
                                     const std::function<uint32_t(uint32_t)>& rank, Xorshift128& rng);

}  // namespace pes::competition
