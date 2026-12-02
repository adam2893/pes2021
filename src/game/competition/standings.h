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

// A team's statistics in one competition: one of the 15 competition slots of 0x14 bytes at team record +0x2EC (FINDINGS "B5 standings
// comparator" and "B5 standings lifecycle"). Layout confirmed on probe 77 (equal to the runtime standings rows on 968 rows of dump 5);
// a free slot holds regulation 0xFFFF and zeros, and free slots may sit between used ones (3 teams on probe 77 dump 5).
// The slots are saved with the career (EditData) and survive the 1 January record purge.
struct CompetitionSlot {
  uint16_t reg = 0xFFFF;                  // +0: regulation id
  uint8_t points = 0;                     // +2: includes a split stage's carried points
  uint8_t played = 0, wins = 0, draws = 0, losses = 0;  // +3..+6
  uint8_t away_wins = 0;                  // +7: wins as the away side of a match without a neutral venue (Competition_Match_VenueNeeded false)
  int32_t goals_for = 0, goals_against = 0;  // +8, +0xC: extra-time goals included
  int32_t away_goals = 0;                 // +0x10: goals as the away side of a match without a neutral venue
};
inline constexpr size_t kCompetitionSlots = 15;
inline constexpr uint16_t kFreeCompetitionSlot = 0xFFFF;

// ---- The game's standings comparator (FINDINGS "B5 standings comparator", "B5 standings lifecycle"; probable: read, and 594 of 594 table
// instances of probe 77 reproduced in order and positions by private-reference/probe77/sort77.cpp). ----
//
// Criterion codes (Competition_Standings_CriterionValues 0x140FC93E0): 1 points, 2 goal difference, 3 goals for, 4 away goals, 5 wins,
// 6 away wins, 7 draws (from the competition slot); 8..11 head-to-head among the clubs of the tied run: 8 points, 9 goal difference,
// 10 away goals, 11 goals (extra-time goals included); 12 a date/regulation rule (not read); 13 the fallback order.
inline constexpr int kCriterionDateRule = 12;   // unsupported: never used by vanilla data (mode 6 only)
inline constexpr int kCriterionFallback = 13;

// Competition_Standings_SetMode (0x140FC8640): the criteria mode of a regulation. Regulations 9, 0x29, 0x4D and 0x68 are forced to mode 1,
// a missing regulation gets mode 9, every other the regulation row's +0x2F8. Assumption: FUN_140AF9A50 (a gate on the regulation, mode 9
// when it fails) holds in a Master League; not read.
uint32_t standings_mode(int reg, bool regulation_exists, uint32_t row_mode);
// Competition_Standings_SetCriteria (0x140FCA510): the mode's list, each ending with 13; mode 9 and unknown modes are [13] alone.
std::vector<int> standings_criteria(uint32_t mode);

struct StandingsRow {
  uint32_t team = 0;           // team handle; the team id (handle >> 14) identifies the club
  int position = -1;           // ranking position from 1; tied clubs share it; -1 before the first sort
  CompetitionSlot stats;       // the team's slot of the regulation
  uint8_t control = 0xFF;      // team +0x41D: 0xFF = CPU; a user club's controller index (0 in a single-player career)
};

// One played match of the regulation (or one of its children), for the head-to-head criteria.
struct HeadToHeadMatch {
  uint32_t home = 0, away = 0;
  int home_goals = 0, away_goals = 0;  // extra time included; penalties ignored
};

struct SortReport {
  int date_rule_runs = 0;  // tied runs that reached criterion 12: left in their order and positions at that level (unsupported, not guessed)
};

// Competition_Standings_SortRun (0x140FCAFA0) over the whole table: per level the criterion's values, a selection sort descending (first
// maximum, swap) with equal values sharing the position, then the same on each tied run with the next criterion. Past the list's end, or
// at 13: the run is ordered by control byte (0xFF last), then team id ascending, and keeps its positions. `rows` is the table in its
// current display order (the selection sort's swaps make the result depend on it). Assumption: the table's gate flags (+0x4DAC, +0x4DAD,
// +0x4DAE) are clear.
SortReport sort_standings(std::vector<StandingsRow>& rows, const std::vector<int>& criteria, const std::vector<HeadToHeadMatch>& matches);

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
