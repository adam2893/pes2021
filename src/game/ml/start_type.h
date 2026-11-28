// The Master League start type's setup branches (K9; FINDINGS 2026-11-27, "K9 Original Lineup: the branch map"). EditData +0x17893F4 is 1
// for Club Team Lineup and 0 for Master League Original Lineup (MenuModeStartType_ApplyChoice). Both modes run every step below; the flag
// selects the branch. Pure logic on plain data; the constructor (platform::construct_world) calls them in the setup's order.
#pragma once
#include <cstdint>
#include <functional>
#include <map>
#include <vector>

#include "ml/career_players.h"
#include "ml/ml_day.h"
#include "ml/regulation_table.h"

namespace pes::ml {

// Competition_RegulationTable_RebuildFromList's start-type step (0x14126F7E0, the branch at 0x14126FA86) on the population (record order)
// and the file rosters (Team.bin id -> player ids, squad order), before the player records are built.
//  * Original Lineup: the user club's squad is stripped (Team_Squad_RemovePlayer: each player state 1, no team), then
//    MLSetup_AssignState10Players (0x141268EE0) appends every record in state 10 (the special club of the user league's region,
//    Competition_MLSetup_AddSpecialClubPlayers) in record order, each state 0 at the user club.
//  * Club Team Lineup: MLSetup_AssignState10Players' other branch: every state-10 record becomes state 2 with no team.
// `file_club` (the club the player's fame and wage are taken at) follows: the user club for the new squad, none for a stripped player.
// Returns the number of state-10 records.
size_t rebuild_user_squad(std::vector<PlayerFile>& files, std::map<uint32_t, std::vector<uint32_t>>& rosters, uint32_t user_club,
                          bool original_lineup);

// MLSetup_CapState3Players (0x14126B340, RebuildFromList callee; K9-R7): the state-3 records in record order; when more than 40, an
// exchange sort by the rating at the registered position (Player_GetRatingByRef(ref, 0xD, 2) = PlayerFile::rating): for each i, the
// entry at i is read once, and every later entry rated above that read value swaps into i (the read value is not refreshed after a swap,
// so the result is not a full sort); then every entry from index 40 on becomes state 2 with no team. Equal to the emulated function on
// probe 40's records edited to 41, 60, 120 and 200 state-3 records (spec_cap_state3.py). Returns the number moved.
size_t cap_state3_players(std::vector<PlayerFile>& files);

// Competition_MLSetup_SwapUserClubDivision (0x141262300), Original Lineup branch (run from RebuildFromList when EditData +0x1789468 is
// 0x3FFFF): when the user league regulation has a division below (+0x304 & 0xC0000000 == 0x40000000 and +0x7E set) and the user club's
// kind is not 0x45, 0x46, 0x49 or 0x4B, the lower division's teams are sorted by Competition_TeamList_SortByValueDesc (key: the team
// rating of the squad at that point, `key`), and the first swaps regulation slots with the user club (Competition_Regulation_SetTeamAt on
// both lists). The club kinds (+0x41C low 7 bits) are exchanged: the user club takes the swapped club's (the game computes it from the
// lower regulation with 0x144ACACE0, relocated, not read; equal to the swapped club's kind on probe 62: probable), the swapped club takes
// the user's. No draw.
// A user club of kind 0x45, 0x46, 0x49 or 0x4B (it plays in no league; `user_league` is then the league the creation menu chose, EditData
// +0x1789400) takes, in both start types, the slot of the lowest-valued club of the division below that league, or of the league itself
// when it has none (read 2026-11-28; see start_type.cpp). `unported` is no longer set.
struct DivisionSwap {
  uint32_t swapped = 0xFFFFFFFFu;  // the swapped club's handle, invalid when nothing moved
  bool unported = false;           // a user club of kind 0x45, 0x46, 0x49 or 0x4B in mode 9
};
DivisionSwap swap_user_division(std::vector<Regulation>& regs, std::vector<Team>& teams, uint32_t user_handle, int user_league,
                                bool original_lineup, const std::function<uint8_t(uint32_t)>& key);

// FUN_141269EF0's Original Lineup branch on the user club's team record: +0x63C = (old & 0xA8000000) | 0x28000000, so the tier (bits 5-8,
// the wage rule's) is 0; the qword at +0x644 (the preset transfer figure Finance_InitBudgets reads, CareerClub::preset) is 0, applied
// by the constructor to the budget inputs; the other fields it resets (+0x640 bits 0-1, +0x658..+0x68C: links and flags, names not
// established) have no World field.
void reset_user_team_record(Team& user);

}  // namespace pes::ml
