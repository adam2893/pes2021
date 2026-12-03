// ML continental (UCL/UEL) group draw.
// Ports ContinentalGroups_Setup (rank sort, priority list, pots, association grouping and sort),
// ContinentalGroups_SplitHalves, ContinentalGroups_PlaceAll (conflict check + two fallbacks) and
// ContinentalGroups_Write, as modelled by src/tools/analysis/groupdraw27.py.
// fidelity: exact on 3 captured draws (probes 27 and 50); the holder and cup champions are inputs;
// fallbacks FUN_141598fc0/FUN_141599f10 not ported (draw_groups returns nullopt there; the caller reports it). Read 2026-12-03:
// 0x141599F10 places the club in the first group of the half whose pot slot is free (no association test); 0x141598FC0 swaps
// with an occupant. 0 of 13 draws (3 captures, 10 audit draws) reach them. Team handles are opaque u32; rank lower = better.
#pragma once
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "competition/league_order.h"

namespace pes::competition {

struct GroupDrawTeam {
  uint32_t handle;
  uint32_t rank;     // club ranking; the exchange sort keeps ties in input order
  int32_t country;   // -1 when a league key is used
  int32_t league;    // -1 when none
  int32_t nation = -1;  // team country code, used only by pot1_priority
};

// Country order of the reg 3 champion list (game table, read 2026-11-05).
inline constexpr int32_t kChampionCountryOrder[] = {0xEC, 0xCC, 0xD2, 0xD7, 0xE4, 0xD0, 0xE6,
                                                    0xEF, 0xE0, 0xC5, 0xEE, 0xBE, 0xD3, 0xCA};

// Country index of a team country code (ContinentalGroups_Setup's champion lookup table, read 2026-11-16); -1 when the
// code is not listed (the game then matches no regulation, and reg 3 pot 1 takes the fallback rank rule).
int country_index(int32_t nation);

// Reg 3 pot 1: the holder (reg 7 list entry 0), then per country in kChampionCountryOrder until `groups` clubs are listed.
// `cup_champions[i]` belongs to kChampionCountryOrder[i]: the champion entry of the country's national super cup when it
// applies (see pes::ml::pot1_cup_champions), else kInvalidTeamHandle. A valid champion settles the country: it is added when
// it is an entrant and not yet listed, and nothing else is tried. Otherwise the fallback takes the entrant of that nation with
// the best rank (the first of the rank order) unless it is listed already; the next best is never taken. Holder omitted when
// not an entrant. Rule (probable): reads of the exe at 0x14159B460 plus 16 of 16 pot-1 slots of probe 27 and 50.
// shortcut: a country with a league whose super cup gives no champion would use the league's current table first; this
// takes the fallback rank rule instead (not exercised by a capture).
std::vector<uint32_t> pot1_priority(uint32_t holder, std::span<const GroupDrawTeam> entrants, unsigned groups,
                                    std::span<const uint32_t> cup_champions);

// Input: the entrant list (size must be 4 * groups, groups even). `priority` (reg 3: holder then champions) goes
// in front of the rank order. Returns groups * 4 handles, half 0 groups first, 4 pots per group; nullopt when the
// game would reach an unported fallback or fail a quota. Random_Percent99 = Xorshift128::below(99).
std::optional<std::vector<uint32_t>> draw_groups(std::vector<GroupDrawTeam> teams_in_input_order, unsigned groups,
                                                 std::span<const uint32_t> priority, Xorshift128& rng);

}  // namespace pes::competition
