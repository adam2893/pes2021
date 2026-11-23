// Constructor stage K4 (docs/ml-constructor-plan-2026-11-20.md): the formation positions and starting slots of a new Master League career.
// Pure logic on plain data.
//
// Positions (confirmed, probe 52: 659 of 659 teams): the team loader FUN_1414F5120 writes each Tactics.bin row of a team into tactic block
// `block` of its formation record, and each TacticsFormation.bin row of that tactic into sub-block `kind`, slot `slot`; Team::pos is kind 0
// of block 0 (formation record +0x40).
//
// Slots (formation record +0x220, roster index per slot, first 11 start), the order probe 55 logged at creation (2008 Team_AutoSelectLineup
// calls between Competition_MLSetup_Run and the first ML_DayDriver):
//   1. load: every squad in PlayerAssignment squad order, so slot s holds roster index s (all 669 teams at Run entry, probe 54);
//   2. Competition_MLSetup_BuildRankings: the national squad pick (FUN_141318D20, 102 calls; not ported, national squads stay empty);
//   3. its last step FUN_1413338C0: with EditData +0x1795D25 set (the user league plays an August-May season), Team_AutoSelectLineup
//      mode 3 for every team whose club slot is in the exe's mask (exe_tables read_lineup_rebuild_kinds) and that has a regulation;
//   4. MLSetup_TransferSteps_Run's loan returns (record order): Team_Squad_RemovePlayer at the loan club (renumber, then the mode 1
//      repair) and Team_Squad_AddPlayer at the owner (append, then the mode 3 rebuild).
// The mode 3 rebuilds write all 40 slots with match::auto_lineup_slots: the XI search and Lineup_AssignB's bench (reconstructed from the
// exe; checked against the emulation oracle, probe 56), with the context cap of each caller (7 in step 3, 0x17 in step 4). The mode 1
// repair (Team_AutoSelectLineup context mode 1 after a removal) is not read: ours locks the kept starters, fills the open slots by the
// mode 3 search and keeps the old bench order (squad.h set_starters) (provisional).
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <utility>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "ml/ml_day.h"
#include "team/rating.h"

namespace pes::ml {

// Team.bin id -> Team::pos (kind 0, block 0 of its tactics). A team without tactics rows is absent. With several block 0 tactics the
// last row wins, as the loader's sequential writes (the vanilla files hold one per block).
std::map<uint32_t, std::array<uint8_t, 11>> formation_positions(const std::vector<pesdb::Tactic>& tactics, const std::vector<pesdb::TacticSlot>& slots);

struct FormationInput {
  std::map<uint32_t, std::array<uint8_t, 11>> positions;   // formation_positions
  std::map<uint32_t, std::vector<uint32_t>> file_rosters;  // Team.bin id -> player ids in PlayerAssignment squad order (the load's squads)
  std::vector<std::pair<uint32_t, uint32_t>> returns;      // (player id, owner Team.bin id): the loan returns in the order the game runs them
  std::set<int> rebuild_kinds;                             // read_lineup_rebuild_kinds
  // shortcut: EditData +0x1795D25 (set by Competition_MLSetup_BuildRankings when the user league's calendar type passes FUN_141577A60);
  // true for the August-May leagues of the probe 52 Arsenal career; the calendar-type read is not ported (plan section 12).
  bool user_league_august_start = true;
  pes::team::RatingTables rating;
};

struct FormationReport {
  size_t positioned = 0;     // teams given positions from the tactics files
  size_t kind_rebuilds = 0;  // step 3 rebuilds
  size_t returns = 0;        // step 4 moves replayed
  size_t roster_mismatch = 0;  // club teams whose replayed roster differs from `w`'s (their slots fall back to roster order)
  enum Step { kNone, kLoad, kKindRebuild, kRepair, kAddRebuild };
  std::vector<Step> last_step;  // per team of `w` (same order): the last step that wrote its slots
};

// Sets every team's pos and, for club teams, slots by the steps above, on `w` after the K1-K3 builds (players with their values, teams with
// handles, kinds and final rosters). National and other non-club teams keep empty rosters and all-0xFF slots (their pick is not ported).
FormationReport build_creation_formations(World& w, const FormationInput& in);

// Team_Squad_RemovePlayer (0x1415720D0) with the transfer flag, on the replay's records: removes `player` (a record index) from the roster,
// renumbers the slot map (slot k becomes empty, entries above k lose one), then, with more than 10 players left (team +0x424 bits 16-22
// above 10), Team_AutoSelectLineup in context mode 1 with cap 0x17 (match::repair_lineup_slots). With 10 or fewer the map keeps its hole
// and its order. False when the player is not in the roster.
bool remove_and_repair(const World& w, Team& t, uint32_t player, const pes::team::RatingTables& rating);

}  // namespace pes::ml
