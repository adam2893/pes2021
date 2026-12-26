// Constructor stage K6 (docs/ml-constructor-plan-2026-11-20.md sections 20-21): the first Competition_Season_BuildSeason of a new career,
// run on the setup's World (K5b) at 1 July (day 181). It is the July switch's path (Competition_Season_EventDriver -> BuildSeason ->
// RunMLSteps steps 0 and 3 -> FillEntrantLists -> BuildFixturesAndEnter / ScheduleMatches per regulation) with creation inputs: no finished
// season exists, so the entrant lists come from the setup's state, not from tables. The July and January builds (season_build.h) stay as
// they are; this is a separate entry point that reuses their fixture, filing and draw code.
// Reference: probe 58 (BuildSeason entry dump, generator state S0, the 12,804 logged draws, the return dump).
#pragma once
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::ml {

// The event keys Competition_Season_EventDriver fires at creation (1 July 2020, day 181): 0 and 3 (probe 58's logged key vector). Unlike the
// July switch (CompetitionTables::switch_regs), key 14 (day -1: regs 1, 58, 103) is not among them. Observed, the driver's filter is not read.
inline const std::vector<int> kCreationEventKeys = {0, 3};
// The keys Competition_Season_EventDriver fires on a creation day: the season events (CompetitionTables::season_events, table order) whose day is
// the creation day's index and whose year is any (-1) or the creation year. Day 181 gives 0 and 3 (probe 58), day 0 gives 1, 2 and 4
// (probes 62e, 62g, 62i to 62l). The driver's own filter is not read; this is the table rule both creation days match.
std::vector<int> creation_event_keys(const CompetitionTables& t, int day, int year);

// The regulations BuildSeason is given (its include vector): the include-table entries of `keys` whose regulation exists in the World, first
// occurrence, include-table order. Probe 58: 91 of 91 ids in order.
std::vector<int> creation_build_regs(const World& w, const CompetitionTables& t, const std::vector<int>& keys = kCreationEventKeys);

struct CreationBuildReport {
  std::vector<int> entries;   // the step's regulation entries, in StoreEntrants' first-store order
  size_t lists_set = 0;       // entries whose list is non-empty after FillEntrantLists
  size_t regs_filed = 0;      // regulations whose fixtures were filed
  size_t records_filed = 0;
  size_t undated = 0;         // filed records without a date (date case not ported)
  std::vector<int> entered;   // Competition_Season_OnCompetitionEntered calls in order (BuildFixturesAndEnter's successes)
  std::vector<std::string> issues;  // unported steps or lists (creation_entrants)
};

// K6c: the whole creation BuildSeason on the setup's World (K5b), in the game's order (read 2026-11-22):
//  1. RunMLSteps keys 0 and 3: the stored entrant lists and their draws (creation_entrants, K6b);
//  2. FillEntrantLists (0x14135BFF0) over the step's entries: ResetRegulation (0x141363040: the round count, +0x300 bits 19-24, to 0) and
//     SetEntrants (0x141522B50: the live list and its count, +0x308 bits 16-22; +0x304 bit 8 = the store's mode, clear for an entry nothing
//     stored);
//  3. BuildFixturesAndEnter (0x1413AC170) for each entry with +0x304 bit 8, kinds 1 (league) and 3 (knockout), through the July build's
//     refile_regulation, which also takes ScheduleMatches' filing draws; the round count becomes the number of filed rounds;
//  4. when key 0 fired, the relocated 0x144AF18E0 (thunk argument 4) appends reg 7's first club to reg 1 (the Club World Cup's holder).
// Kind 2, 5 and 6 entries file nothing; kind 4 (BuildKind4) has no entry with bit 8 at creation (regs 3 and 5 are stored in mode 0).
// The derived World fields (regs, reg2_teams, league_keys) follow the new lists.
CreationBuildReport run_creation_build(World& w, const MlTables& t, pes::competition::Xorshift128& rng, int year,
                                       const std::vector<int>& keys = kCreationEventKeys);

}  // namespace pes::ml
