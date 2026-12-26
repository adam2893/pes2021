// The new-season build the game runs at the 1 July season switch (calendar events 0 and 3, day 181): the regulations of
// those events (CompetitionTables::switch_regs, the include-table entries) are reset, given their new entrant lists, and their
// fixtures are filed again (Competition_Season_BuildSeason 0x1413156E0 -> RunMLSteps -> FillEntrantLists 0x14135BFF0,
// ResetRegulation 0x141363040). Pure logic on the World; written from the data of probes 42 and 47 (FINDINGS 2026-11-13),
// the list rules are fitted to one switch each (probe 47 is the test, probe 42 has no SE lines): fidelity probable.
//
// Lists (rule per family, all from the finished season's tables and results):
//  * a league with a division below (MlTables-free pairs 17/79, 18/82, 19/80, 20/81, relegated 3/3/3/2): the top stayers worst
//    first, then the promoted (playoff winner first, then the direct places in table order); the lower league takes the
//    relegated worst first, then its stayers in table order. The league that holds the user's club is shuffled by
//    order_user_league (the relation data is a hook: related-club handling needs Derby.bin, which the World does not hold).
//  * a league without movement: its final table in order. A split league (period 12, groups of periods 13 and 14): the two
//    group tables one after the other; its aggregate twin (type 6) copies it.
//  * a national cup: its old list, shuffled (the game draws; the draw is not logged, the set is exact).
//  * a super cup: league champion and cup winner; one club that won both meets the runner-up its row of the game's table names (season_lists.cpp).
//  * regs 7 and 1: the CL winner with the EL winner / alone. CL qualifiers, groups and EL (regs 2, 3, 5): the slot table picks.
//  * every other touched regulation (and the children of regs 3 and 5) gets no list and loses its records.
// Records: a regulation with a list of two or more clubs files its fixtures again (league: league_round_table /
// league_matches; cup: knockout_matches; dates from the date case of the regulation id) in its old record slots.
#pragma once
#include <map>
#include <vector>

#include "ml/continental_next.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct SeasonBuildReport {
  size_t touched = 0;          // regulations of the switch events that exist in the world
  size_t lists_set = 0;        // new lists written
  size_t regs_freed = 0;       // regulations left without records and list
  size_t regs_filed = 0;       // regulations whose fixtures were filed again
  size_t records_filed = 0;
  size_t records_freed = 0;    // old records not reused by a new one
  size_t undated = 0;          // new records without a date (date case not ported or no row for the round)
  std::vector<int> kept;       // regulations whose list the rules could not build (old list kept)
};

// The new lists by regulation id (see above). Draws (cup shuffles, the user league) come from `rng`.
// The draws run in the game's fill order (draw_lists): user league, national cups (team-rating sort, then pots of 4), CL qualifiers, reg 59.
// `keys` (team handle -> rating byte) are the cup sort's keys; the game takes them before the season development, so a caller that has
// developed the squads already passes the earlier ones. Null: computed from the world.
// `given`: lists the caller knows better than the rules (a test that replays a logged switch gives the lists the rules do not reproduce yet:
// regs 2 (as the game shuffles it), 5 and 91); they replace the derived ones before the draws, so each draw still runs on the given list.
// `trace` (diagnostic): the slot rows of the CL groups, qualifiers and EL with the club or the reason a slot stayed empty (continental_next.h).
std::map<int, std::vector<uint32_t>> season_lists(const World& w, const MlTables& t, pes::competition::Xorshift128& rng,
                                                  const std::map<uint32_t, int>* keys = nullptr,
                                                  const std::map<int, std::vector<uint32_t>>& given = {}, std::vector<SlotTrace>* trace = nullptr);
// Competition_Season_BuildEuropeanNext (0x141364240) -> Competition_NextList_BuildByKind types 0, 1, 2: next season's regs 3, 2 and 5
// by the slot rules above, as they stand today, undrawn (the caller draws reg 2 and stores the lists; day_season_end_draw).
std::map<int, std::vector<uint32_t>> european_next_lists(const World& w, const MlTables& t);
// Competition_Qual_HasEuropeanPlace (0x141352FC0): the clubs that hold a place in regs 3, 2 or 5 before the European play-offs (151, 159) are set
// up: the slot rows' clubs and the holders alone, without the lists' later fill (0x1413560E0 runs the picks only).
std::set<uint32_t> european_place_holders(const World& w, const MlTables& t);

// Team_GetRatingValue type 6 of one team (0x141519780): the best-11 average of its player ratings (40..99), over the whole roster.
int team_rating_value(const World& w, const DevelopmentTables& t, const Team& tm);
// Team handle -> the same average as the season's builds see it: the players flagged to retire (+0x13C bit 26) have left by then, so
// they are left out here for a world whose switch has not moved them yet. Elsewhere use team_rating_value.
std::map<uint32_t, int> season_team_keys(const World& w, const DevelopmentTables& t);

// Files the fixtures of `reg` for `list` (type 1: league, type 3: knockout) at the lowest free record indices; the caller has freed the
// regulation's old records (run_season_build frees all touched regulations first). Sets w.reg_teams[reg]. Returns the new record indices (file_match
// draws are made in index order when `file_draws`). fidelity: exact for the record shape on probe 47 (sides where the list is the game's).
// calendar_year != 0: dates count from 1 January of that year (calendar-year regulations); roll_day != 0: a day from that number on counts from 1 January of the year before.
std::vector<uint32_t> refile_regulation(World& w, const CompetitionTables& t, int reg, const std::vector<uint32_t>& list,
                                        pes::competition::Xorshift128& rng, bool file_draws = true, size_t* undated = nullptr, int calendar_year = 0, int roll_day = 0);

// Runs the whole build on the world (call once after run_day has reached 1 July, with run_season_switch).
SeasonBuildReport run_season_build(World& w, const MlTables& t, pes::competition::Xorshift128& rng, const std::map<uint32_t, int>* keys = nullptr,
                                   const std::map<int, std::vector<uint32_t>>& given = {});

// The 1 January build of the calendar-year regulations (the year-turn events' include entries, CompetitionTables::year_turn_regs, except regs 8, 9, 15 and their
// children, which the continental builder files): the same steps as run_season_build with their own list rules. `year` is the new calendar year. Lists,
// from the finished tables (probe 45, the 1 January 2022 step, SE log against the dump of 30 December 2021): the promotion pair 29 / 163 (4 clubs move, as the
// July pairs); a league without movement: its final table; the aggregate (type 5, regs 51 and 119): the two parts' points added, both parts take that order;
// a national cup: the new lists of the leagues of its area, sorted by team rating and drawn in pots (as the July cups); a super cup: champion and cup
// winner. A regulation without a rule is freed without a list: regs 10, 16, 160, 161 (the game frees them too).
// `given` here holds final lists (the game's order, a test that replays the step): they are not sorted or drawn again, unlike the July build's.
SeasonBuildReport run_year_build(World& w, const MlTables& t, int year, pes::competition::Xorshift128& rng, const std::map<uint32_t, int>* keys = nullptr,
                                 const std::map<int, std::vector<uint32_t>>& given = {});

// The World Cup qualifiers (regs 36 to 40 and their group children; include table key 11, event day 216 = 5 August of 2020, 2024, 2028 ...).
// Read 2026-11-17: Competition_Season_YearTurnStepC 0x141366070 (key 11) -> FUN_14135E760 per reg 0x24..0x28 -> FUN_141556200 (entrant picker) ->
// DrawByRegulation -> FUN_1415299B0 (pot draw) -> Competition_Season_StoreEntrants (children get equal slices, FUN_141545F00), then FillEntrantLists
// (ResetRegulation frees every record of the key's regulations) and RegisterAll (records in include-table order).
//  * entrants: the regulation's entry key (0x14150C930: regs 36..40 -> keys 0, 2, 3, 4, 1), teams with 11 or more squad players, the best
//    +0x30C & 0x7F by national ranking (user-controlled sides first); matches the 2021 lists of probe 38 (68 of 68 teams, 5 of 5 regulations).
//  * groups: +0x304 >> 24 & 0x3F groups, one team per pot of the ranking-sorted list, pots shuffled (the order inside a pot is random).
//  * dates (inferred): the date cases 12 to 15 (0x14298E480, 0x14298E4D0, 0x14298E550, 0x14298E630) are day numbers; a day before 216 falls in year + 1,
//    the rest in `year` (2020-21 records of probe 38: every one of 90 + 30 + 20 + 12 + ... dates). `given` replaces a master's picked list (a test).
struct WcBuildReport {
  size_t records_freed = 0, lists_set = 0, regs_filed = 0, records_filed = 0, undated = 0;
};
WcBuildReport build_wc_qualifiers(World& w, const MlTables& t, int year, pes::competition::Xorshift128& rng,
                                  const std::map<int, std::vector<uint32_t>>& given = {});
// The same step for include keys 12 and 13 (Competition_Season_YearTurnStepC: key 12 runs FUN_14135E760 on regs 0x2C, 0x2E, 0x68; key 13 on
// 0x29), read 2026-11-29. Entry keys (0x14150C930): 0x29 -> 0, 0x2C -> 4, 0x2E -> 1, 0x68 -> 2 then 3. DrawByRegulation (0x14155A600) sends
// 0x29, 0x2C and 0x68 to the same pot draw (FUN_1415299B0) as 0x24..0x28. Key 13 (reg 41 and its six group children) is checked against the
// 2020 step's result in probe 38 (ml_wc_qual). Key 11 is build_wc_qualifiers.
// DrawByRegulation sends reg 0x2E (key 12, a 14-team knockout) to Competition_Season_DrawPots: every team of entry key 1, sorted by team rating
// and dealt from pots of 4. Probe 114 (5 August 2023): the game's list, put back through the slot table, gives pots in rating order.
// `keys`: the events due on the same day, in event-table order (11, 12, 13). All their regulations are reset first, then every list is drawn,
// then the fixtures are filed, whose kick-off draws follow the lists' (exact on probe 115's 5 August 2020 step, ml_wc_qual part G).
// Key 9 (every year): the friendlies of the manager's national team, below.
WcBuildReport build_include_keys(World& w, const MlTables& t, const std::vector<int>& keys, int year, pes::competition::Xorshift128& rng,
                                 const std::map<int, std::vector<uint32_t>>& given = {});
// The year of an include key's day-216 season event on a day of `date_year` (Competition_Season_EventDriver compares its low 2 bits); -1 when
// absent. The driver loads the event table for every step, and the loader adds 1 to key 13's year only while the date is in 2020 or 2021
// (apply_loader_year_bump), so key 13 fires in 2020, 2023, 2027 ... Probe 114: reg 41 is drawn again on 5 August 2023, dated July 2024.
int include_key_event_year(const CompetitionTables& t, int key, int date_year);
// The entrants of one regulation FUN_14135E760 builds (36 to 41, 44, 104) in group order (see above); empty when an entry key or the
// regulation is missing.
std::vector<uint32_t> wc_qualifier_entrants(const World& w, int reg, pes::competition::Xorshift128& rng);
// The friendlies of the manager's national team until next July (regulation 56; Competition_Reg56_OnEvent9 0x14135D620, 0x14135F380; read 2026-12-25):
// his team and its opponents, each met once at home on an international day. 12 opponents, 10 in a year in which the World Cup, a continental
// tournament or its qualifiers begin on the same day, 6 (Europe) or 4 when the World Cup's qualifiers begin, none for South America then. They
// come from the world ranking: the first 15, for a team below the 15th place those above it, at most 25; shuffled, taken from the back.
// Empty without a national team: the old matches go all the same.
inline constexpr int kNationalFriendlies = 56;
std::vector<uint32_t> national_friendlies(const World& w, const CompetitionTables& t, int year, pes::competition::Xorshift128& rng);
// ResetRegulation of every regulation of an include-table event key: frees their records and lists. Returns the records freed.
// (Key 10: the World Cup's regs 34 and 35 and the eight group children, freed on 5 August of the year before the next tournament.)
size_t free_include_key(World& w, const CompetitionTables& t, int key);

}  // namespace pes::ml
