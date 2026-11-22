// Constructor stage K6 (docs/ml-constructor-plan-2026-11-20.md sections 20-21): the first Competition_Season_BuildSeason of a new career,
// run on the setup's World (K5b) at 1 July (day 181). It is the July switch's path (Competition_Season_EventDriver -> BuildSeason ->
// RunMLSteps steps 0 and 3 -> FillEntrantLists -> BuildFixturesAndEnter / ScheduleMatches per regulation) with creation inputs: no finished
// season exists, so the entrant lists come from the setup's state, not from tables. The July and January builds (season_build.h) stay as
// they are; this is a separate entry point that reuses their fixture, filing and draw code.
// Reference: probe 58 (BuildSeason entry dump, generator state S0, the 12,804 logged draws, the return dump).
#pragma once
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// The event keys Competition_Season_EventDriver fires at creation (1 July 2020, day 181): 0 and 3 (probe 58's logged key vector). Unlike the
// July switch (MlTables::switch_regs), key 14 (day -1: regs 1, 58, 103) is not among them. Observed, the driver's filter is not read.
inline const std::vector<int> kCreationEventKeys = {0, 3};

// The regulations BuildSeason is given (its include vector): the include-table entries of `keys` whose regulation exists in the World, first
// occurrence, include-table order. Probe 58: 91 of 91 ids in order.
std::vector<int> creation_build_regs(const World& w, const MlTables& t, const std::vector<int>& keys = kCreationEventKeys);

}  // namespace pes::ml
