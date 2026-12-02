// The standings of a regulation from World data: the teams' competition slots (team +0x2EC, Team::competitions) and the played match
// records of the regulation and its children, sorted by the game's comparator (competition/standings.h).
// Read: Competition_Standings_Update (0x140FCB660) fills per-club statistics from the slots (Competition_Standings_FillStats 0x140FC9210)
// and the head-to-head results from the regulation's match slots (Competition_Fixture_CollectMatchSlots 0x140FC8E20), then sorts with
// Competition_Standings_SortRun (0x140FCAFA0). probable (FINDINGS "B5 standings comparator": 594 of 594 tables on probe 77).
#pragma once
#include <cstdint>
#include <vector>

#include "competition/standings.h"
#include "ml/ml_day.h"

namespace pes::ml {

// The team's slot of the regulation, or nullptr when it has none.
const pes::competition::CompetitionSlot* competition_slot(const Team& t, int reg);
pes::competition::CompetitionSlot* competition_slot(Team& t, int reg);

// Played or loaded-with-result records of `reg` and of the regulations whose parent (+0x76) is `reg`, in record order. Records the
// 1 January purge removed are gone from the World too, so they drop out of head-to-head as in the game.
std::vector<pes::competition::HeadToHeadMatch> head_to_head_matches(const World& w, int reg);

// The criteria list of the regulation (standings_mode from the row's +0x2F8, then standings_criteria).
std::vector<int> regulation_criteria(const World& w, int reg);

// Rows for `teams` (handles, in the table's current display order) with their slot statistics of `reg`; a team without a slot of the
// regulation counts zeros (shortcut: FillStats' no-slot case is not read; probe 77 has no such row in a sorted table).
// control: shortcut: Team::user stands for team +0x41D == 0 (a single-player career); a second user (game kind 10) is not modelled.
std::vector<pes::competition::StandingsRow> standings_rows(const World& w, int reg, const std::vector<uint32_t>& teams);

// Sorts `rows` (standings_rows) as the game sorts the regulation's table.
pes::competition::SortReport sort_regulation_standings(const World& w, int reg, std::vector<pes::competition::StandingsRow>& rows);

}  // namespace pes::ml
