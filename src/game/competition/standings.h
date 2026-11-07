// League table from played match records (probe 40, FINDINGS "league standings from the match records").
// Points 3/1/0. Tie-break on equal points: when `head_to_head_first`, points from the matches among the clubs tied
// on points come first; then goal difference, then goals for; remaining ties keep first-seen order.
// fidelity: exact for the reg 19 champion (head-to-head) and reg 79 / 80 positions 3-6 (goal difference) on probe 40.
// guess: the tie-break selector (regulation +0x30C bits 8-11 == 2 means head-to-head first) rests on two cases;
// which regulations have playoffs, and the tie-break beyond goal difference, are not read.
#pragma once
#include <cstdint>
#include <vector>

namespace pes::competition {

struct PlayedMatch {
  uint32_t home = 0, away = 0;
  int home_goals = 0, away_goals = 0;
};

struct StandingRow {
  uint32_t team = 0;
  int played = 0, points = 0, goals_for = 0, goals_against = 0;
};

// Best club first.
std::vector<StandingRow> league_table(const std::vector<PlayedMatch>& matches, bool head_to_head_first);

}  // namespace pes::competition
