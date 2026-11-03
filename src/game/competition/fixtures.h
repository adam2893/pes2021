// League round table: which round each pair of teams meets in, and who is at home.
// Port of Competition_FixtureBuilder_RoundTable (0x1413F3E00) with its setup (0x1413F29E0, 0x1413F30F0),
// FINDINGS 2026-11-03 league fixtures. fidelity: exact (all 800 cells of the game's 20-team double round
// robin match; odd counts and other leg counts are checked by properties only).
#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace pes::competition {

struct Pairing {
  uint32_t round = 55;  // 55 (0x37) = no match (the game's fill value; also the bye with an odd team count)
  uint32_t home = 2;    // 1 = the row team is at home, 0 = away, 2 = no match
};

// table[leg][i][j] for team indices i, j in the regulation's team order. With an odd team count the
// table gets one extra (dummy) index; its matches are the byes and stay {55, 2}.
// legs: regulation +0x308 >> 29. first_home: the builder's third argument.
using RoundTable = std::vector<std::vector<std::vector<Pairing>>>;
RoundTable league_round_table(uint32_t teams, uint32_t legs, bool first_home);

// Rounds the game reserves for the league: (teams - 1) * legs, or teams * legs when odd (setup +0x38).
uint32_t league_round_count(uint32_t teams, uint32_t legs);

// One calendar entry from the game's date tables: day of the year (season runs from day ~181; days below
// 180 fall in the next calendar year), round index, and a flags word (2 in the big-league table).
struct RoundDate {
  int32_t day = 0, round = 0, flags = 0;
};

// Big-league calendar (date-switch case 5, helper 0x141582550 in the pinned exe; FINDINGS 2026-11-03
// fixture dates): the 38-entry base calendar, minus the rounds a smaller league does not play, renumbered.
// drop14/drop16/drop18: the game's removal lists for <15, <17 and <19 teams (12, 8 and 4 round numbers).
// For each listed round the first entry with that round is erased; then rounds are renumbered 0..n-1.
std::vector<RoundDate> big_league_calendar(std::span<const RoundDate> base, uint32_t teams,
                                           std::span<const int32_t> drop14, std::span<const int32_t> drop16,
                                           std::span<const int32_t> drop18);

}  // namespace pes::competition
