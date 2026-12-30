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
bool plays_in(const World& w, const Team& t, int reg);   // it has a slot for the regulation or stands in its list of teams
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

// Which writer a result goes through: the simulated match record (Competition_TeamSlot_UpdateFromRecord 0x141333E10) or the user's
// played live match (Competition_TeamSlot_UpdateFromLiveMatch 0x14134A200). Read 2026-12-02 (decompile; the record variant's parent
// write checked in the disassembly).
enum class SlotUpdateSource { Record, LiveMatch };

// Adds a played match to both sides' competition slots: played + 1; won: points + 3, wins + 1; drawn: points + 1, draws + 1; lost: losses
// + 1 (Competition_MatchRecord_TeamOutcome); goals for / against with extra time; the away side of a match without a neutral venue
// (Competition_Match_VenueNeeded false) also adds its goals to away goals and a win to away wins. A side without a slot of the regulation
// is skipped (Record) or written into slot 0 (LiveMatch: the game's pointer falls back to the first slot). Then, when the regulation's kind
// (its parent) differs and takes team slots (lists_team_competition) and the side has its slot, the same result goes to that slot; the
// Record variant sets that slot's away wins to its wins plus the away-win flag (a game bug, probe 77: every reg 51 slot holds wins or
// wins + 1 there). Not ported: the Record variant's per-team call FUN_14152C730 (team, match id), unread.
void update_competition_slots(World& w, const Match& m, SlotUpdateSource src);

// Competition_TeamSlot_ClearForRegulations (0x141314350), the team-slot part: every team's slot of a listed regulation becomes free
// (regulation 0xFFFF, all fields 0). Read 2026-12-02 (the function also frees the regulations' records and the players' +0xF0 entries;
// those parts are not here).
void clear_competition_slots(World& w, const std::vector<int>& regs);

// Competition_Team_AddEnteredCompetition (0x14134A920), then Competition_Team_CopySplitStageByte (0x14134A540), for a regulation the game
// enters (Competition_Season_OnCompetitionEntered, after BuildFixturesAndEnter's build), `live` being the live list the build set (the
// regulation row's +0x170). Read 2026-12-02 (disassembly):
//  * when lists_team_competition(reg): each valid team of `live` without a slot of the regulation writes its id
//    into its first free slot (the other fields stay as they are; none when all 15 are used);
//  * split carry: when the regulation's period (+0x308 >> 23 & 0x3F) is 13, 14 or 15 (Competition_Regulation_ChildrenByPeriod's list of
//    its own country), the phase is the first regulation of its country (+0x30C >> 7 & 0x3F, regulation table order) with period 12; for
//    country 8 or 11 each live-list team holding both slots gets the phase slot's points halved rounding up ((p >> 1) + (p & 1), a byte),
//    for 12 or 15 copied; other countries nothing.
void enter_competition(World& w, int reg, const std::vector<uint32_t>& live);

// Sorts `rows` (standings_rows) as the game sorts the regulation's table.
pes::competition::SortReport sort_regulation_standings(const World& w, int reg, std::vector<pes::competition::StandingsRow>& rows);

// The regulation's whole table, best first, with positions: the clubs holding a slot of it in team id order, then sorted; a split league's
// (type 6) from the tables of its phases (Competition_Standings_UpdateAggregate).
std::vector<pes::competition::StandingsRow> standings_table(const World& w, int reg);
// The table as the game's runtime block holds it: standings_table once it has been sorted, which is with the regulation's first match, or at once in a
// second phase that carries points over. Before that every position is -1 and the rows have the order of the club list (29 tables of a captured block).
std::vector<pes::competition::StandingsRow> held_standings_table(const World& w, int reg);

}  // namespace pes::ml
