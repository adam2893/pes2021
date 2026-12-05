// ScoutComponent_CallerB (0x140F1DC80): the user club's daily scout check, run by the day step (MlOptions::scout_day) in the place of
// the one-draw placeholder Block::Scout. Read from the decompile (private-reference/b3/dec2/0x140f1dc80.c) and FINDINGS 2026-11-29
// "schedule"; acceptance in private-reference/b3/notes.md "CallerB wiring".
// Order: the gate; on a stop-status-2 day every slot's flag byte (+0x18) cleared; FUN_140F1BA30 (scout_upkeep); then, unless today is
// the season's first day (+0x178946C): FUN_140F1D080 (scout_update_ratings), per record with +0x1C set one Below(1000) (draw < 30 / the
// active count and no chosen player: ScoutComponent_Step mode 1; else last search valid and more than 13 days ago: mode 0), and
// FUN_140F1B8A0 (a non-empty list stamps World::scout_list_date with tomorrow).
// shortcut: the gate's date branch (+0x1789488 clear: today after Calendar_NextContractWindowEnd) is not ported; it reports an issue and
// the check does not run. +0x1789488 is set in every captured dump. port it with the gate's date helper.
// shortcut: EditData +0x17B5788 >= 0 is taken as true (World::streaks models bits 0-27 of that word; bit 31 is never set in a dump, as
// event_day_status assumes). port it when the word's high bits are read.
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

}  // namespace pes::scout
