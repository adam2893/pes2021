// ScoutComponent_CallerB (0x140F1DC80): the user club's daily scout check, run by the day step (MlOptions::scout_day) in the place of
// the one-draw placeholder Block::Scout. Read from the decompile (private-reference/b3/dec2/0x140f1dc80.c) and FINDINGS 2026-11-29
// "schedule"; acceptance in private-reference/b3/notes.md "CallerB wiring".
// Order: the gate; on a stop-status-2 day every slot's flag byte (+0x18) cleared; FUN_140F1BA30 (scout_upkeep); then, unless today is
// the season's first day (+0x178946C): FUN_140F1D080 (scout_update_ratings), per record with +0x1C set one Below(1000) (draw < 30 / the
// active count and no chosen player: ScoutComponent_Step mode 1; else last search valid and more than 13 days ago: mode 0), and
// FUN_140F1B8A0 (a non-empty list stamps World::user_wake_date with tomorrow).
// The gate's first-window branch (+0x1789488 clear) is ml::first_window_open (settings audit, session 131).
// A dismissed manager's scouts do nothing (EditData +0x17B5788 bit 31, World::Job::dismissed).
// Fidelity: scout_day_test W2 (leg A, three days chained, natural state): probable until it passes; the Step and helpers keep their own.
#pragma once
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::scout {

struct ScoutDayReport {
  bool gated = false;      // the gate held and the check ran
  size_t draws = 0;        // Below(1000) calls
  size_t steps = 0;        // ScoutComponent_Step calls
  std::vector<std::string> issues;
};

// FUN_140F1B8A0's date: today + 1 by its own month table (February 28 always; April, June, September, November 30; else 31).
uint32_t scout_list_next_day(uint32_t today);

// `stop_status_2`: EditData +0x178950D (the day status of the stop is 2). Needs w.scout (else an issue, no draw).
ScoutDayReport scout_day(ml::World& w, const ml::MlTables& t, bool stop_status_2, pes::competition::Xorshift128& rng);

// ScoutComponent_CallerA (0x140F1DB90), the scouts' part of MLMode_DailyComponentsStep on the day `today` the step arrives at. Behind the same
// gate, 0x140F1B5C0 posts the found list to the manager and the list is emptied: the first player of grade 6 to 8 alone (msg::kScoutedSpecial), else how
// many there are (msg::kScoutedPlayers). No draws.
// Its other part, a search with the stops setting 31 ("Never") on event-0x31 days, cannot run: that event is not in the game's event table
// (0x14298A9E0) and in none of 172 dumps. A calendar that does hold it is reported.
// Fidelity: probable (decompile and assembly); the wake dates of probe 114 stay in the past between finds, so the list does not persist.
void scout_post_day(ml::World& w, const ml::MlTables& t, uint32_t today, std::vector<std::string>& issues);

// The manager's orders to one of his three scouts, as the scouting menu writes them when it closes (0x140B685D0, static). The search then waits its two
// weeks from today. False without a change for a choice the menu does not have: the position must belong to the group (`kind`), 13 being any of it.
struct ScoutOrder {
  bool active = true;
  uint32_t kind = 1;       // 0 the weakest positions of the squad, 1 everybody, 2 forwards, 3 midfielders, 4 defenders, 5 goalkeepers
  uint32_t position = 13;  // for the kinds 2 to 4
  uint32_t region = 0;     // 0 everywhere, 1 to 24 without 19: a league or a part of the world, the rows of ScoutTables::filter_rows
  uint32_t mode = 5;       // 1 overall rating, 2 still developing, 3 utility players, 4 player skills, 5 no preference
  bool within_budget = true;
};
bool set_scout_order(ml::World& w, size_t scout, const ScoutOrder& order);
// The manager has read that this scout finds nobody (0x140B45940): the mark at his order goes.
void scout_report_read(ml::World& w, size_t scout);

// What an order's region is to the menu: its country (-1: the whole world or a part of it), and the competitions there that keep their clubs from season to
// season, whose emblems stand on the map (0x140B6A6F0).
struct ScoutArea { int country = -1; std::vector<int> competitions; };
ScoutArea scout_area(const ml::World& w, const ScoutTables& t, uint32_t region);

// The scout block of a new career: ScoutComponent_InitBlock (0x140F1C8F0) and then MLSetup_TransferSteps_Run's third pass (0x140F1DEB0), which
// dates every record with the career's first day and makes record 0 active (kind 0) and the others inactive (kind 1). Draws nothing.
// Fidelity: exact on the fields probe 92's block still holds from the setup (scout_day_test).
ScoutBlock scout_creation_block(uint32_t career_start);

}  // namespace pes::scout
