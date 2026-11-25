// Constructor stage K7 (docs/k7-stage3-2026-11-25.md): the contracts, wages and loan ends a new Master League career starts with.
// The setup's Competition_MLSetup_BuildRankings (0x1412695B0) runs the contract remap, then the loan-end normalisation; the loan
// returns (career_squads.h) follow in MLSetup_TransferSteps_Run. Read from:
//   MLSetup_RemapContracts    0x14156B980 (its first loop; the second fills the squad meter, K7b)
//   MLSetup_ContractYears     0x14156CE00
//   MLSetup_FlagPlayer        0x141574970 (its draw)
//   MLSetup_NormalizeLoanEnds 0x141574A20
// fidelity: exact on probe 64 (one career, setting 0): with the same inputs, the remap's output and generator and the normalisation's
// output equal the game's, byte for byte over the fields below (oracle_prod typed; FINDINGS 2026-11-25).
//
// Not stored, as nothing reads them: the club's confederation (+0x140 bits 27-29), the FlagPlayer bit (+0x144 bit 30; its draw is
// made, so the generator stays in step) and the +0x168 date. The remap's user-player branch (EditData +0x1819540) is not modelled:
// at Master League creation that ref is the invalid ref (probe 64), and the loop skips records with the invalid ref first, so the
// branch never runs.
#pragma once
#include <cstdint>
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

// The generator as the remap finds it (probe 64 A): the seed word, then Random_Xorshift128's initial words (Marsaglia's 362436069,
// 521288629 and 88675123). Where the setup takes the seed word from is not read.
pes::competition::Xorshift128 creation_generator(uint32_t seed);

// MLSetup_ContractYears: a contract that is missing or ends on or before the season start draws 1 + below(2, 3, 5 or 2 by age);
// a later one keeps the whole years from the season start to its end moved onto the contract windows.
int contract_years(uint32_t contract, int age, const ContractSetup& s, pes::competition::Xorshift128& rng);

// The remap's first loop, over the players in record order (`files` parallel to w.players: the Player.bin contract end and the
// stored wage). Sets every player's wage (the wage rule at the club in squad slot 0) and contract (year and month; the end day is
// the month's last), and clears the loan of a player without a club or whose owner is invalid. Draws from `rng` as the game does.
void remap_contracts(World& w, const std::vector<PlayerFile>& files, const MlTables& t, const ContractSetup& s,
                     pes::competition::Xorshift128& rng);

// MLSetup_NormalizeLoanEnds without the drop option (its flag is 0 at creation, probe 64): each valid loan's end moves onto the
// loan-end windows and back a year at a time while it is after the contract end; an invalid loan is cleared.
void normalize_loan_ends(World& w, const ContractSetup& s);

}  // namespace pes::ml
