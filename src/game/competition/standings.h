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

// Tie-break on equal points: goal difference then goals for; head-to-head points first, then goal difference, goals for;
// head-to-head points, then head-to-head goal difference, then goal difference, goals for.
// Selected by the regulation's +0x30C bits 8-11: 2 head-to-head; 13 (reg 118, one tie: 1996 over 5206 on probe 48, who lead 3-3 on points
// and by one goal in the head-to-head but trail by five on goal difference) head-to-head goals; every other value goal difference (flags 1,
// 3, 8 and 11 reproduce the new lists of regs 17, 20, 21, 22, 30 and 50; the comparator table itself is not read). probable.
enum class TieBreak { GoalDifference, HeadToHead, HeadToHeadGoals };
constexpr TieBreak tie_break_of_flag(unsigned flag) { return flag == 2 ? TieBreak::HeadToHead : flag == 13 ? TieBreak::HeadToHeadGoals : TieBreak::GoalDifference; }

// Best club first.
std::vector<StandingRow> league_table(const std::vector<PlayedMatch>& matches, TieBreak rule);
inline std::vector<StandingRow> league_table(const std::vector<PlayedMatch>& matches, bool head_to_head_first) {
  return league_table(matches, head_to_head_first ? TieBreak::HeadToHead : TieBreak::GoalDifference);
}

}  // namespace pes::competition
