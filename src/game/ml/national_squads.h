// Constructor stage K4, the national squads: MLSetup_PickNationalSquads (0x141318D20), the first step of Competition_MLSetup_BuildRankings
// in game kinds 9 and 10, before Competition_Ranking_Build. For every national team (team +0x420 & 0x1C000000 == 0x4000000) in record
// order it calls NationalSquad_Pick (0x1413162E0) with the user-squad flag 0 and the numbering flag 1, then Player_UpdateDerivedState
// (0x1415234E0) on every record. Nothing draws.
//
// NationalSquad_Pick, as read (2026-11-27):
//   1. candidates: every player record in record order with a valid ref, state nibble (+0x13C & 0xF) not 5 or 6, and nationality (+0x144)
//      equal to the team's (+0x418). The user player's checks (EditData +0x1819540) do not apply: that ref is invalid in Master League
//      (probes 57, 58, 60).
//   2. 23 slots: the formation's 11 positions (TacticBlock_GetSlotPosition, kind 0), the same 11 again, then position 0.
//   3. FUN_1413179A0 mode 2: for each slot in order, of the candidates not yet in a slot, those with state nibble != 4, +0x13C bit 26 clear,
//      +0x148 (days out) 0, Player_ClassCapped != 0 and a non-zero playable flag at the slot's position; the highest
//      Player_GetPositionRatingByRef(position, condition 2) wins, the first on a tie. When a slot is left empty, mode 3: the same pass with
//      none of these checks, over every slot (a filled slot is replaced by the best unused candidate, when there is one).
//   4. the old members' team slot 1 (+0x130) cleared, Team_ClearRoster, then each filled slot appended in slot order with squad number
//      slot + 1 (the numbering flag), team slot 1 = the team.
//   5. tactic +0x248..+0x24D = 0xFF, then Team_AutoSelectLineup mode 3 with Lineup_Context_Init's cap 0x17 (match::auto_lineup_slots) and
//      Lineup_FinaliseA (match::lineup_captain) from the load's captain index.
// Not modelled (no World field): team slot 1 (+0x130), the six tactic bytes, the kind-10 branch (+0x1798AB4) and the user national squad
// (+0x1798AC8; flag 0 here), which is always the roster of the manager's nation.
//
// Player_UpdateDerivedState writes only the player's 15 competition discipline entries (+0xF0, 4 bytes each): by the confederation of the
// nationality's national team it frees some competition ids and adds others (FUN_14158A740). It reads nothing the pick writes, and no
// World field holds +0xF0 (match_day.h: ML suspensions are not modelled), so nothing is recomputed.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ml/ml_day.h"
#include "team/rating.h"

namespace pes::ml {

struct NationalSquads {
  size_t teams = 0;         // national teams picked
  size_t mode3 = 0;         // teams that needed the mode 3 pass
  size_t short_squads = 0;  // teams left with an empty slot after it
};

// --- In season ---

inline constexpr int kCallUpDay = 21;  // the calendar event of the six days a year on which squads are named (20 August, 21 September, 29 October, 15 March, 25 May, 22 June)

// Whether a computer's national team names a squad on the call-up day of that date (0x141317EC0): in March of the years after a leap year only Europe does, in
// September and October of a leap year all but South America.
bool names_squad(const World& w, uint32_t nation, uint32_t date);

// The competition a day's call-up is for (0x141516C90); nullopt when `date` is neither a call-up day nor the day after. 56, the friendlies, without a national
// team. With one: of the tournaments and qualifying rounds of its confederation the one that plays next, whoever takes part; 56 when none has a fixture with both teams known.
std::optional<int> call_up_competition(const World& w, uint32_t date);

// The national squads' part of ML_DayStep_Outer (0x141318C70): on a call-up day every national team picks its 23 players anew and numbers them by the rule of ml/shirt_numbers.h.
// The manager's team keeps the squad once named for him (UserNationalSquad_Update 0x141318100): a new one only when he has taken over the team since,
// else its line-up is repaired. No draws. Fidelity: exact on ten captured call-up days (national_squads_day_test).
void national_squads_day(World& w, const pes::team::RatingTables& t, std::vector<std::string>* issues = nullptr);

// --- The manager's own choice ("National Team selection") ---

// He can change the squad of his nation only on a call-up day (0x140F0F9C0, entry 0x47).
bool may_choose_national_squad(const World& w);
// Who can come in, in record order (0x141520CB0, kind 13): every player of the nation who is not in the squad; the injured are not left out.
std::vector<uint32_t> national_candidates(const World& w);
// One man for another (0x1415229C0): the new one stands last in the squad and gets a number by the rule; the line-up is made anew and the takers of set
// pieces are forgotten. False, and nothing changes, when it is not the day, `leaves` is not in the squad or `comes` cannot be chosen.
// Fidelity: exact on two captured exchanges (national_squads_day_test).
bool change_national_player(World& w, const pes::team::RatingTables& t, uint32_t leaves, uint32_t comes);

// load_captains: team handle -> the load's captain as a roster index into the team's file roster (formation +0x251; 0xFF none). Teams
// need their formation positions (Team::pos) set. Sets each national team's roster, slots and captain.
NationalSquads pick_national_squads(World& w, const pes::team::RatingTables& t, const std::map<uint32_t, uint8_t>& load_captains);

// Competition_Ranking_Build's second loop: (handle, Team_ComputeStrength) of every national team in record order, the strength being the
// sum of the 11 largest (player rating byte + min(field 0x30, 7)) over the roster (competition::club_strength).
std::vector<std::pair<uint32_t, uint32_t>> national_strengths(const World& w, const pes::team::RatingTables& t);

}  // namespace pes::ml
