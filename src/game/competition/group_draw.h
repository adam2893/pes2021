// ML continental (UCL/UEL) group draw.
// Ports ContinentalGroups_Setup (rank sort, priority list, pots, association grouping and sort),
// ContinentalGroups_SplitHalves, ContinentalGroups_PlaceAll (conflict check + two fallbacks) and
// ContinentalGroups_Write, as modelled by src/tools/analysis/groupdraw27.py.
// fidelity: exact on 2 captured draws (probe 27); champion/holder selection is an input;
// fallbacks FUN_141598fc0/FUN_141599f10 not ported (draw_groups returns nullopt there, which matches the game
// restoring the input list). Team handles are opaque u32; rank lower = better.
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

// Reg 3 pot 1 (guess: probe 50 contradicts it, 2 of 8 clubs differ from the game's pot 1 on season 3 day 237, where a
// country's champion is not its best-ranked entrant; the real rule needs the previous season's champions): the holder (reg 7 list entry 0), then per country in kChampionCountryOrder
// the entrant of that nation with the best rank (lowest; ties keep input order), skipping chosen clubs, until
// `groups` clubs are listed. Holder omitted when not an entrant.
std::vector<uint32_t> pot1_priority(uint32_t holder, std::span<const GroupDrawTeam> entrants, unsigned groups);

// Input: the entrant list (size must be 4 * groups, groups even). `priority` (reg 3: holder then champions) goes
// in front of the rank order. Returns groups * 4 handles, half 0 groups first, 4 pots per group; nullopt when the
// game would reach an unported fallback or fail a quota. Random_Percent99 = Xorshift128::below(99).
std::optional<std::vector<uint32_t>> draw_groups(std::vector<GroupDrawTeam> teams_in_input_order, unsigned groups,
                                                 std::span<const uint32_t> priority, Xorshift128& rng);

}  // namespace pes::competition
