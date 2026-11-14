// The new-season build the game runs at the 1 July season switch (calendar events 0 and 3, day 181): the regulations of
// those events (MlTables::switch_regs, the include-table entries) are reset, given their new entrant lists, and their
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
//  * a super cup: league champion and cup winner (the runner-up of the league when the champion won the cup).
//  * regs 7 and 1: the CL winner with the EL winner / alone. CL qualifiers, groups and EL (regs 2, 3, 5): the slot table picks.
//  * every other touched regulation (and the children of regs 3 and 5) gets no list and loses its records.
// Records: a regulation with a list of two or more clubs files its fixtures again (league: league_round_table /
// league_matches; cup: knockout_matches; dates from the date case of the regulation id) in its old record slots.
#pragma once
#include <map>
#include <vector>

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
std::map<int, std::vector<uint32_t>> season_lists(const World& w, const MlTables& t, pes::competition::Xorshift128& rng,
                                                  const std::map<uint32_t, int>* keys = nullptr,
                                                  const std::map<int, std::vector<uint32_t>>& given = {});

// Team handle -> team rating (best-11 average of the player ratings, 40..99) of every team in the world.
std::map<uint32_t, int> season_team_keys(const World& w, const MlTables& t);

// Files the fixtures of `reg` for `list` (type 1: league, type 3: knockout) at the lowest free record indices; the caller has freed the
// regulation's old records (run_season_build frees all touched regulations first). Sets w.reg_teams[reg]. Returns the new record indices (file_match
// draws are made in index order when `file_draws`). fidelity: exact for the record shape on probe 47 (sides where the list is the game's).
std::vector<uint32_t> refile_regulation(World& w, const MlTables& t, int reg, const std::vector<uint32_t>& list,
                                        pes::competition::Xorshift128& rng, bool file_draws = true, size_t* undated = nullptr);

// Runs the whole build on the world (call once after run_day has reached 1 July, with run_season_switch).
SeasonBuildReport run_season_build(World& w, const MlTables& t, pes::competition::Xorshift128& rng, const std::map<uint32_t, int>* keys = nullptr,
                                   const std::map<int, std::vector<uint32_t>>& given = {});

}  // namespace pes::ml
