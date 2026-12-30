// Constructor stage K4 (docs/ml-constructor-plan-2026-11-20.md): the formation positions and starting slots of a new Master League career.
// Pure logic on plain data.
//
// Positions (confirmed, probe 52: 659 of 659 teams): the team loader FUN_1414F5120 writes each Tactics.bin row of a team into tactic block
// `block` of its formation record, and each TacticsFormation.bin row of that tactic into sub-block `kind`, slot `slot`; Team::pos is kind 0
// of block 0 (formation record +0x40).
//
// Slots (formation record +0x220, roster index per slot, first 11 start), the order probe 55 logged at creation (2008 Team_AutoSelectLineup
// calls between Competition_MLSetup_Run and the first ML_DayDriver):
//   1. load: every squad in PlayerAssignment squad order, so slot s holds roster index s for all 40 slots, also past the roster count (all
//      669 teams at Run entry, probe 54; probes 58 and 60: the 97 clubs no later step rewrites); the
//      captain (+0x251) is the roster index of the first row with the PlayerAssignment captain flag (Pesdb_LoadTeams 0x1414F62C9);
//   1b. Original Lineup only: MLSetup_Run's Team_AutoSelectLineup on the user team (mode 3, cap 0x17), before BuildRankings;
//   2. Competition_MLSetup_BuildRankings: the national squad pick (FUN_141318D20, 102 calls; ml/national_squads.h, run before this; a
//      national team with a roster keeps the pick's slots and captain here);
//   3. its last step FUN_1413338C0: with EditData +0x1795D25 set (the user league plays an August-May season), Team_AutoSelectLineup
//      mode 3 for every team whose club slot is in the exe's mask (exe_tables read_lineup_rebuild_kinds) and that has a regulation;
//   4. MLSetup_TransferSteps_Run's loan returns (record order): Team_Squad_RemovePlayer at the loan club (renumber, then the mode 1
//      repair) and Team_Squad_AddPlayer at the owner (append, then the mode 3 rebuild).
// Every Team_AutoSelectLineup of these steps ends with Lineup_FinaliseA (match::lineup_captain), and a removal renumbers the captain
// (squad_detail::renumber_after_removal). The mode 3 rebuilds write all 40 slots with match::auto_lineup_slots: the XI search and Lineup_AssignB's bench (reconstructed from the
// exe; checked against the emulation oracle, probe 56), with the context cap of each caller (7 in step 3, 0x17 in step 4). The mode 1
// repair after a removal is match::repair_lineup_slots (read 2026-11-23, probe 63 oracle) through ml::remove_and_repair. fidelity: exact,
// 555 of 555 club slot tables and captains at BuildSeason entry on probes 58 and 60, 659 of 659 teams on probe 52.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "ml/ml_day.h"
#include "team/rating.h"

namespace pes::ml {

using pes::team::TacticBlocks;
// The four option codes of a team, from the table inside the exe's code (platform read_tactic_options).
using TacticOptions = std::map<uint32_t, std::array<uint8_t, 4>>;

// Team.bin id -> the tactics blocks the load gives its coach: Pesdb_LoadTeams 0x1414F5120 (formations, flags and sliders of blocks 0 and 1, block 2 a copy
// of 0), then 0x1414F89B0 (the options a block's formations allow). A team without tactics rows is absent; a later row of the same block wins.
std::map<uint32_t, TacticBlocks> load_tactics(const std::vector<pesdb::Tactic>& tactics, const std::vector<pesdb::TacticSlot>& slots, const TacticOptions& options);

struct FormationInput {
  std::map<uint32_t, TacticBlocks> tactics;                // load_tactics
  std::map<uint32_t, std::array<uint8_t, 6>> file_takers;  // Team.bin id -> the load's set-piece takers (index of the row in the file's squad)
  std::map<uint32_t, std::vector<uint32_t>> file_rosters;  // Team.bin id -> player ids in PlayerAssignment squad order (the load's squads)
  std::map<uint32_t, uint32_t> file_captains;              // Team.bin id -> player id of the load's captain (CareerClub::captain)
  // Team.bin id -> the load's captain byte where the squad was replaced after the load (the Original Lineup user club: the byte is the
  // file squad's index, kept when RebuildFromList replaces the squad); used instead of load_captain for those teams
  std::map<uint32_t, uint8_t> captain_bytes;
  std::vector<std::pair<uint32_t, uint32_t>> returns;      // (player id, owner Team.bin id): the loan returns in the order the game runs them
  std::set<int> rebuild_kinds;                             // read_lineup_rebuild_kinds
  // EditData +0x1795D25: set by Competition_MLSetup_BuildRankings on the August-start branch (ml::august_start of the user league's
  // calendar type, career_contracts.h).
  bool user_league_august_start = true;
  // Master League Original Lineup: MLSetup_Run runs Team_AutoSelectLineup on the user team (mode 3, Lineup_Context_Init's cap 0x17) after
  // the loan loader and before BuildRankings, with its tactic's six role bytes cleared
  bool user_rebuild_at_load = false;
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

// Pesdb_LoadTeams' captain (store 0x1414F62C9): the roster index of the team's flagged PlayerAssignment player (`file_captains`, by
// Team.bin id); 0xFF when the team has none or he is not in the roster.
uint8_t load_captain(const Team& t, const std::vector<Player>& players, const std::map<uint32_t, uint32_t>& file_captains);

// Sets every team's pos and, for club teams, slots by the steps above, on `w` after the K1-K3 builds (players with their values, teams with
// handles, kinds and final rosters). National teams with a roster (the pick's) keep their slots and captain; other non-club teams get
// all-0xFF slots and no captain.
FormationReport build_creation_formations(World& w, const FormationInput& in);

// Completes a career saved before version 40, which held only the positions of the first formation. A computer's coach never changes his tactics, so he has
// those of the team the files give him (exact). The manager's, whose first club such a save does not name, are chosen by rule: the tactics of his club
// if its positions are the saved ones, else of the first team in the files' order with them, else the first block with the saved positions; as national
// coach, whose record no file fills, the first block comes first. Takers: chosen anew from the eleven, as for a team without any.
// Records that have their tactics stay as they are. Returns one note per rule applied, for the report of the load.
std::vector<std::string> complete_tactics(World& w, const std::map<uint32_t, TacticBlocks>& of_team, const std::map<uint32_t, uint32_t>& team_of_coach_id,
                                          const pes::team::RatingTables& rating);
// The load's last word on role 2 (0x141504360, for every team after Pesdb_LoadTeams): the file has no flag of its own for it, so of the first eleven rows,
// without the holders of roles 0 and 1, the player with the highest score takes it (the first maximum; a goalkeeper by his own position counts 1).
// `roster`: record index per row of the file's squad, one past the end for a row without a player record.
uint8_t load_third_taker(const World& w, const std::vector<uint32_t>& roster, const std::array<uint8_t, 6>& takers, const pes::team::RatingTables& rating);
// What every line-up selection ends with (Lineup_FinaliseA and Lineup_FinaliseB): the captain and the set-piece takers for the slots of `t`. `sim`: sim_team(w, t).
void finalise_lineup(const World& w, Team& t, const pes::match::SimTeam& sim, const pes::team::RatingTables& rating);
// Team_AutoSelectLineup in context mode `mode` on `t` (all 40 slots, match::auto_lineup_slots with context cap `cap`), then Lineup_FinaliseA from its
// current captain (match::lineup_captain). An empty roster is left as it is. `his_match`: for the manager's match of the day or on the page of his game plan
// (SimTeam::user_match), here and below.
void rebuild_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap, int mode = pes::match::kLineupRebuild, bool his_match = false);
// Team_AutoSelectLineup mode 1 on the team's current slot map (cap 0x17 from Lineup_Context_Init, before a match lineup_cap), then Lineup_FinaliseA's captain.
void repair_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap = 0x17, bool his_match = false);
// The choice for the manager's club where the original asks his setting "Auto-Select Lineup" (coach record +0x257, 0 as 1: only the repair).
void choose_team_lineup(const World& w, Team& t, const pes::team::RatingTables& rating, int cap = 0x17, bool his_match = false);


}  // namespace pes::ml
