// ML Libertadores and AFC Champions League draws, as modelled by src/tools/analysis/contdraw24.py (exact on probe
// 24: output lists and generator state). Addresses in db/seeds.
//   reg 8  (Libertadores playoff): deal_by_association (league_order.h) with groups = clubs / 2.
//   reg 15 (AFC groups): the same on each half of the list.
//   reg 9  (Libertadores groups): association-constrained pot placement, then the group order is shuffled.
// fidelity: exact on one capture per draw (probe 24); reg 9's pass B, level 2 and fallback never ran (probable).
#pragma once
#include <cstdint>
#include <functional>
#include <vector>

#include "competition/league_order.h"

namespace pes::competition {

using AssociationFn = std::function<int32_t(uint32_t)>;

// League area (Competition.bin area of the league's competition) -> association country code, from the game's
// league-key table (read 2026-11-05). Areas absent here, and 0xFFFF, mean "use the club's own country".
inline constexpr int32_t kLeagueAreaCountry[][2] = {
    {2, 0xCC},  {4, 0xEC},  {5, 0xD7},  {6, 0xE4},  {3, 0xD0},  {7, 0xE0},  {8, 0xC5},  {9, 0xE6},  {10, 0xEE},
    {0x1B, 0xBE}, {0xF, 0xE8}, {0xE, 0xE2}, {0xC, 0xCB}, {0xB, 0xE3}, {0xD, 0xED}, {0x10, 0x92}, {0x11, 0x90},
    {0x12, 0x93}, {0x14, 0x7C}, {0x13, 0x94}, {0x15, 7}, {0x1C, 0x24}, {0x16, 0xFFFE}, {0x17, 0xFFFD},
    {0x18, 0xFFFC}};

// The association key of these drawers: the league's country when the club plays in a league whose area maps to
// one, else the club's own country (Team.bin). league_area < 0 = no league.
int32_t continental_association(int32_t league_area, int32_t own_country);

// ContinentalGroups_DealHalves (reg 15): deal_by_association on the first half, then on the second half.
std::vector<uint32_t> deal_halves(const std::vector<uint32_t>& teams, unsigned groups, const AssociationFn& assoc,
                                  Xorshift128& rng);

// ContinentalGroups_PlaceByAssociation (reg 9). `sorted` is the entrant list in pot order (the caller sorts:
// clubs not from reg 8 by club rank, then reg 8 clubs by club rank). Pot = index / groups. Clubs are taken in
// association buckets (first-seen order); each goes to the first group whose pot slot is free and that holds fewer
// than `level` clubs of its association in other pots (level 1, then 2); pass B swaps a pot occupant into another
// free group; else the first free slot. Then the group order is shuffled (shuffle_msvc) and groups are written
// pot by pot. Empty slots are 0xFFFFFFFF.
std::vector<uint32_t> place_by_association(const std::vector<uint32_t>& sorted, unsigned groups,
                                           const AssociationFn& assoc, Xorshift128& rng, unsigned levels = 2);

// Competition_TeamList_SortByClubRank: exchange sort, swap when rank[j] < rank[i] (lower = better).
void sort_by_club_rank(std::vector<uint32_t>& teams, const std::function<uint32_t(uint32_t)>& rank);

}  // namespace pes::competition
