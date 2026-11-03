// League round table: which round each pair of teams meets in, and who is at home.
// Port of Competition_FixtureBuilder_RoundTable (0x1413F3E00) with its setup (0x1413F29E0, 0x1413F30F0),
// FINDINGS 2026-11-03 league fixtures. fidelity: exact (all 800 cells of the game's 20-team double round
// robin match; odd counts and other leg counts are checked by properties only).
#pragma once
#include <cstdint>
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

}  // namespace pes::competition
