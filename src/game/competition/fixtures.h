// League round table: which round each pair of teams meets in, and who is at home.
// Port of Competition_FixtureBuilder_RoundTable with its Setup and InitTable (names in db/seeds),
// FINDINGS 2026-11-03 league fixtures. fidelity: exact (all 800 cells of the game's 20-team double round
// robin match; odd counts and other leg counts are checked by properties only).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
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

// Trim a base calendar by team count: the first tier whose limit exceeds `teams` supplies a list of round
// numbers; for each the first entry with that round is erased, then rounds are renumbered 0..n-1 (FINDINGS 2026-11-03
// fixture dates). No tier matches: renumber only.
struct TrimTier {
  uint32_t below;                  // applies when teams < below
  std::span<const int32_t> drop;   // round numbers to remove
};
std::vector<RoundDate> trim_calendar(std::span<const RoundDate> base, uint32_t teams, std::span<const TrimTier> tiers);

// Big-league calendar (date-switch case 5): trim_calendar with tiers <15, <17, <19 teams (12, 8 and 4 rounds).
std::vector<RoundDate> big_league_calendar(std::span<const RoundDate> base, uint32_t teams,
                                           std::span<const int32_t> drop14, std::span<const int32_t> drop16,
                                           std::span<const int32_t> drop18);

// Cup-style lists carry flag 0/1 pairs (first/second leg). The regulation's mode (record +0x300 >> 29) filters
// them: mode 0 erases every flag-0 entry and turns flag 1 into 2; mode 1
// does the same only for rounds 53 and 54 (0x35, 0x36); other modes change nothing.
std::vector<RoundDate> apply_date_mode(std::vector<RoundDate> rows, uint32_t mode);

// Regulation state the date lookup reads at runtime. None of it is mapped to the file layout yet except as noted.
struct DateRegulation {
  bool found = true;      // the regulation record exists (Competition_RegulationTable_Find != null)
  uint32_t mode = 2;      // record +0x300 >> 29 (not mapped to the file)
  uint32_t teams = 0;     // record +0x308 bits 16-22 (= +0x30a & 0x7f, the team count; matches the RTE lines)
  uint32_t period = 0;    // record +0x308 bits 23-28 (file bit 108, FINDINGS); 12 or 13..15 select a list
  uint32_t legs = 0;      // record +0x308 >> 29 & 7 (cases 10 and 16: 2 = home and away, 1 = single round)
};

// The game's static tables for one date-switch case (read from the exe by the caller).
//  rows[0]: main list; rows[1]: list for period 13..15 (cases 42, 51, 54).
//  Case 1 (ids 2-6) uses rows[0..3] = the lists of id 2, id 3 and 5, id 4, id 6.
//  drop: the trim lists of a trim case, in tier order.
struct DateCaseData {
  std::array<std::span<const RoundDate>, 4> rows;
  std::array<std::span<const int32_t>, 3> drop;
};

// Fixture date list for regulation `id` (1..175) taking the case `date_case` the game's id-to-case byte table gives it.
// Ported cases: 1, 2, 3 (ids 8 to 10, 76 to 78), 4 (ids 15, 16), 35 (id 106), 20 (id 47), 21 (id 48), 5, 6, 7, 8, 9, 22, 23, 24, 25, 27, 28, 29, 30, 31, 32, 33, 34, 37, 38, 39, 40, 41, 42, 43, 47, 51, 54, 57, 58, 59, 60, 61, 62 (empty).
// Cases 7, 9, 23, 24, 33, 40, 41, 58 to 61 (the calendar-year leagues, cups and super cups, ids 29 to 31, 54, 55, 67, 68, 97, 126 to 132, 163 to 169) are read from the
// decompile only (probable): their lists are checked against the game's records in ml_year_build.
// nullopt for any other case. fidelity: exact against the 58 captured lists (tests/behaviour/competition).
std::optional<std::vector<RoundDate>> fixture_dates(uint32_t date_case, uint32_t id, const DateRegulation& reg,
                                                    const DateCaseData& data);

// One league match as the fixture-record builder creates it (Competition_FixtureBuilder_EmitLeague).
// slot14/slot18: the team handles written at match record +0x14 and +0x18. +0x14 is the home team (confirmed
// against the game's schedule screen). The row team goes to +0x18 (away) when its cell's home flag is 1, else to +0x14.
struct LeagueMatch {
  uint32_t round = 0;
  uint32_t slot14 = 0, slot18 = 0;
};

// Matches in the game's creation order: round ascending, then leg, row i, column j > i; byes (the dummy
// index of an odd table) are skipped. teams: the regulation's team handles in builder order.
// shortcut: the game drops a match silently when its round's fixture record already has 16 entries or the
// 13000-record match table is full; not modelled (no shipped league hits either).
std::vector<LeagueMatch> league_matches(const RoundTable& table, std::span<const uint32_t> teams);

// Competition_FixtureBuilder_BuildLeague (0x1413F36C0) builds the groups of some regulations from fixed tables of
// {round, home index, away index} instead of league_round_table: children (k << 10) | base of the CL and EL (bases 3,
// 5; 0x1413F3C30), the Libertadores (9, 0x4D; 0x1413F40F0), the AFC (0xF; 0x1413F3A60) and the World Cup (0x22: legs 1
// 0x1413F42C0, legs 2 0x1413F3C30), k = 1..8 (EL 1..12). A triple is kept while round < legs * 3 (legs = +0x308 >> 29).
// Competition_FixtureBuilder_SpecialGroupStepB (0x1413F3010) then checks the table against the team count; a mismatch
// (anything but 4 teams) falls back to the round table. Returns nullopt where the round table applies. Matches in
// league_matches order. fidelity: exact (tables read 2026-12-02; they equal the patterns measured on probes 43, 38).
std::optional<std::vector<LeagueMatch>> group_builder_matches(uint32_t reg, uint32_t legs, std::span<const uint32_t> teams);

// One knockout match record (Competition_FixtureBuilder_BuildKnockout). kind: 2 single leg, 0/1 first/second leg
// (the second leg swaps the sides). A side not known yet is kBye (the winner of an earlier tie).
constexpr uint32_t kBye = 0xFFFFFFFFu;
struct KnockoutMatch {
  uint32_t round = 0, kind = 2, slot14 = 0, slot18 = 0;
  uint32_t tie = 0;  // the tie's position in its round's bracket (the fixture record entry index, Competition_Knockout_EmitTie)
};

// Round code for a round of `size` slots in a bracket of `bracket` slots: 0x2e first round of a large bracket,
// 0x2f, 0x30, 0x31, 0x32 by bracket/size, 0x33 quarter, 0x34 semi-final, 0x35 final; 0x37 = none.
uint32_t knockout_round_code(uint32_t bracket, uint32_t size);

// Bracket = teams with a kBye after every team whose bye_after entry is non-zero. Records in creation order:
// round by round, tie by tie, legs by kind. First round: ties with a bye emit nothing. Second round: a side is the
// real team of a first-round pair that held a bye, else kBye. Later rounds: both kBye.
// single_leg(round code) says whether that round is one leg.
// shortcut: the regulation-specific override lists, two byes in one pair and the final's special rules are not
// modelled; revisit when a regulation needs them. fidelity: exact for the 44-team England Cup capture.
std::vector<KnockoutMatch> knockout_matches(std::span<const uint32_t> teams, std::span<const int32_t> bye_after,
                                            const std::function<bool(uint32_t round)>& single_leg);

// Competition_Regulation_IsSingleLegRound: whether a knockout round is one leg. type = record +0x84,
// date_mode = +0x300 >> 29, entrants = (+0x308 >> 16) & 0x7f, round = the round code.
// Types 2 and 5 are not decided here (returns false): regulation_single_leg handles them through child regulations.
// fidelity: exact for types 1, 3, 4 and the rest (read from the decompile).
bool knockout_single_leg(uint32_t type, uint32_t date_mode, uint32_t entrants, uint32_t round);

// One live regulation, reduced to what the leg rule reads: id, parent regulation id (+0x76), type (+0x84),
// date_mode, entrants as in knockout_single_leg.
struct RegulationLegInfo { uint16_t id = 0, parent = 0xFFFF; uint32_t type = 0, date_mode = 0, entrants = 0; };

// Competition_Regulation_IsSingleLegRound. Missing id -> false. Types 2 and 5 scan all regs in order for children
// (parent == id): all children must share one type (a type-0 child leaves the scan state at 0, so a later child
// overwrites the chosen child; ported literally), none -> false, else the rule for the child. Others use
// knockout_single_leg. fidelity: exact.
// shortcut: the game treats table indices >= 300 as a blank record; not modelled (live counts seen are 199).
// A parent cycle recurses forever, as in the game.
bool regulation_single_leg(std::span<const RegulationLegInfo> regs, uint16_t id, uint32_t round);

// The calendar day of a match: the first date entry with the match's round and kind (league kind 2), or -1
// when there is none (the game then never files the match under a day).
int32_t match_day(std::span<const RoundDate> dates, uint32_t round, uint32_t kind = 2);

}  // namespace pes::competition
