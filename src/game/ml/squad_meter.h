// Constructor stage K7b: the squad meter a new Master League career starts with (EditData +0x1674D98, World::squad_meter). The contract
// remap's second loop (MLSetup_RemapContracts 0x14156B980) inserts one entry per player of the user club's squad, in squad order
// (MLSquadMeter_Insert 0x140F068E0); the same loop's user-squad stats table (EditData +0x1675158) has no production reader and is not built.
// Read from the decompiles of the loop, Player_TeamImportance (0x14156FDB0), its sort (FUN_141678F00: MSVC std::sort, which for
// at most 32 entries is the stable insertion sort FUN_141569E80), TacticBlock_GetSlotPosition (0x1414C61D0) and FUN_14151C000.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <vector>

#include "ml/career_players.h"
#include "ml/ml_day.h"

namespace pes::ml {

// FUN_14151C000: the (team, player) pair is one of MlTables::club_icons (the player id with bit 18 cleared and masked 0x8FFFFFFF).
bool is_club_icon(const MlTables& t, uint32_t team_handle, uint32_t player_id);

// Player_TeamImportance with its third argument 0 (the caller's): the player's standing in `team`'s formation. For each of the 11
// formation slots (`positions`, TacticBlock_GetSlotPosition kind 0) the player can play (the position's playable flag), his rank among
// the squad (1 + the squad mates who can play it with a higher position rating at condition 2) x 100; entries sorted by position code
// (stable); a position held by several slots divides the first entry's value by the count; the minimum value over the entries left,
// / 100, divided by the number of entries at the minimum when there are several (plus minimum / 100 - 1 above 100); 3.0 when the
// player can play no slot or the result x 10 is above 29; 5.0 for an invalid player or team. Single-precision float, as the game.
float team_importance(const World& w, const MlTables& t, uint32_t player, const Team& team, const std::array<uint8_t, 11>& positions);

// The development phase each player holds at the remap is 0x12 exactly when the setup's phase pass (FUN_141329EF0, before the remap,
// on the squads after the loan loader) leaves it so: the player is a club icon of the last club team in record order whose squad holds
// him, and the loader did not set phase 0x13 (Player.bin, PlayerFile::phase_19). The pass's other phase rules (PlayerDev_NextPhase,
// whose phase 0x12 row is flagged out; the user club's special phases 0x14 to 0x16) never give 0x12. `files` parallel to w.players.
std::vector<bool> creation_icon_phases(const World& w, const MlTables& t, const std::vector<PlayerFile>& files);

// A player's meter value at the user club (FUN_14156D0E0, inlined in the remap's second loop): 20 when his phase is 0x12 or his home
// club (Player::home_club, +0x14C) is the user club, else by his age-curve class (Player_AgeCurveClass) and team importance x 100
// (above 100: 40 / 30 for classes 0 / 1, else 60 / 50; class 2: 30); at most 100.
int meter_value(const World& w, const MlTables& t, const std::vector<bool>& icon_phase, uint32_t player,
                const Team& user, const std::array<uint8_t, 11>& user_positions);

// The remap's second loop: one entry per player of the user club's squad, in squad order (the World as the remap sees it).
std::map<uint32_t, int> creation_squad_meter(const World& w, const MlTables& t, const std::vector<bool>& icon_phase, const std::array<uint8_t, 11>& user_positions);

// The user club's handlers for the moves of the loan returns (MLTransfer_Player_Move posts message 0x10C0015 through FUN_140F16FA0): a
// player who left the user club's squad loses his entry (FUN_140F069E0, any message type but 1; the move's is 2), a player who joined it
// gets meter_value (FUN_140EF3DC0). `user_before`: the user club's squad at the remap. The joiners are valued on the squad after all the
// returns (probable: the post's immediate-delivery flag is 0, so delivery is deferred; valuing each on the squad right after its own
// move gives the same values on probes 52, 58, 60 and 64).
void update_meter_after_returns(World& w, const MlTables& t, const std::vector<bool>& icon_phase,
                                const std::vector<uint32_t>& user_before, const std::array<uint8_t, 11>& user_positions);

}  // namespace pes::ml
