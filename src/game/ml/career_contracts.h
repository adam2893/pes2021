// Constructor stage K7 (docs/k7-stage3-2026-11-25.md): the contracts, wages and loan ends a new Master League career starts with.
// The setup's Competition_MLSetup_BuildRankings (0x1412695B0) runs the contract remap, then the loan-end normalisation; the loan
// returns (career_squads.h) follow in MLSetup_TransferSteps_Run. Read from:
//   MLSetup_RemapContracts    0x14156B980 (its first loop; the second fills the squad meter, K7b)
//   MLSetup_ContractYears     0x14156CE00
//   MLSetup_FlagPlayer        0x141574970 (its draw and record +0x144 bit 30, Player::f147 bit 6; stored since session 108)
//   MLSetup_NormalizeLoanEnds 0x141574A20
// fidelity: exact on probe 64 (one career, setting 0): with the same inputs, the remap's output and generator and the normalisation's
// output equal the game's, byte for byte over the fields below (oracle_prod typed; FINDINGS 2026-11-25).
//
// Not stored, as nothing reads them: the club's confederation (+0x140 bits 27-29). The +0x168 date is handed to the setup pass (below). The remap's user-player branch (EditData +0x1819540) is not modelled:
// at Master League creation that ref is the invalid ref (probe 64), and the loop skips records with the invalid ref first, so the
// branch never runs.
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/career_players.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct ContractSetup {
  uint32_t season_start = kDateInvalid;  // EditData +0x178946C, the season's first day
  int setting = 0;                       // EditData +0x1795D20, a setup option: 0 and 3 give the later contract dates
  // Calendar event dates (Date_FromMonthDay 0x141575680: the first calendar day holding the event; only month and day are used).
  uint32_t event5 = kDateInvalid, event8 = kDateInvalid;     // the contract windows
  uint32_t event15 = kDateInvalid, event17 = kDateInvalid;   // the loan-end windows (event types 0xF and 0x11)
};

// The setup's values Competition_MLSetup_BuildRankings (0x1412695B0) derives before the remap:
// - `setting` (EditData +0x1795D20) is the user league's calendar type: Regulation_GetCalendarType of the user club's league regulation
//   (Competition_Team_GetLeagueRegulation mode 0 = first_league_regulation), 1 when that is 5;
// - the season start (+0x178946C) is 2020-08-01 when Calendar_IsAugustStart(type) holds, else 2020-01-01. Calendar_IsAugustStart's body is
//   protector-transformed code and is not read; its answer is taken from the captures for the types they cover (probable): 0 and 3
//   August (probes 52, 58, 64; probe 60), 1 January (probe 52 run 3). Types 2 and 4 are unreachable on vanilla data (no league-type
//   regulation has them); for them the start is left invalid and an issue is reported;
// - the four calendar event dates the remap and the normalisation read, from w.event_first (dump-sourced, K8: Calendar_EventsForDate).
// Every missing input is added to `issues`.
ContractSetup creation_contract_setup(const World& w, const MlTables& t, uint32_t user_team, std::vector<std::string>* issues);
// The user league's calendar type as the setup stores it (EditData +0x1795D20; 1 for type 5), and whether Calendar_IsAugustStart holds for
// it (types 0 and 3; false for 1; nullopt for the types no capture covers, 2 and 4).
int user_calendar_type(const World& w, const MlTables& t, uint32_t user_team);
std::optional<bool> august_start(int calendar_type);

// The generator as the remap finds it (probe 64 A): the seed word, then Random_Xorshift128's initial words (Marsaglia's 362436069,
// 521288629 and 88675123). Where the setup takes the seed word from is not read.
pes::competition::Xorshift128 creation_generator(uint32_t seed);

// MLSetup_ContractYears: a contract that is missing or ends on or before the season start draws 1 + below(2, 3, 5 or 2 by age);
// a later one keeps the whole years from the season start to its end moved onto the contract windows.
int contract_years(uint32_t contract, int age, const ContractSetup& s, pes::competition::Xorshift128& rng);

// The remap's first loop, over the players in record order (`files` parallel to w.players: the Player.bin contract end and the
// stored wage). Sets every player's wage (the wage rule at the club in squad slot 0) and contract (year and month; the end day is
// the month's last), and clears the loan of a player without a club or whose owner is invalid. Draws from `rng` as the game does.
// `record_168` (optional) receives record +0x168 per player (lines 96-110 of 0x14156B980): 2020-07-01 when the slot-0 club's calendar
// type is 0 or 3 and the setting is 0 or 3, else 2020-01-01. Its one reader known is the tracker setup pass (ml/user_entries.h), which
// runs during the same creation, so the World does not hold it.
void remap_contracts(World& w, const std::vector<PlayerFile>& files, const MlTables& t, const ContractSetup& s,
                     pes::competition::Xorshift128& rng, std::vector<uint32_t>* record_168 = nullptr);

// MLSetup_NormalizeLoanEnds without the drop option (its flag is 0 at creation, probe 64): each valid loan's end moves onto the
// loan-end windows and back a year at a time while it is after the contract end; an invalid loan is cleared.
void normalize_loan_ends(World& w, const ContractSetup& s);

}  // namespace pes::ml
