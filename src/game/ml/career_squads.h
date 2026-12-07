// Constructor stage K3 (docs/ml-constructor-plan-2026-11-20.md): the club squads and loan fields of a new Master League career, from the
// file rosters and Player.bin loans. Two steps, in the setup's order (docs/k7-stage3-2026-11-25.md):
//   1. the loan loader (team::load_ml_loans: MLSetup_LoadLoans 0x14126A8F0), in the creation record order (ml::creation_population);
//   2. after the contract remap and MLSetup_NormalizeLoanEnds (ml/career_contracts.h), the returns of the loans that end before the
//      season start (MLTransfer_LoanReturns_Run 0x140F17730, the first pass of MLSetup_TransferSteps_Run 0x140F68300).
// Pure logic on plain data.
//
// Not covered here (left as they are, named provisional by the caller): the other transfer passes of MLSetup_TransferSteps_Run
// (0x140F0A230, 0x140F1DEB0, 0x140F31E50, not read), the national squads (emptied by the setup, picked again by a later
// step not read), the transfer and loan list flags (player +0x14A bits 1-3) and the user-club option of the loan loader (K8).
#pragma once
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include "ml/career_players.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct SquadReport {
  size_t loaded = 0, returned = 0;  // loans held at the return step, and those returned
  std::vector<std::pair<uint32_t, uint32_t>> returns;  // (player id, owner Team.bin id) of the returned loans, in the order they run (record order)
};

// `players` and `files` are parallel, in record order (files: Player.bin loan owner and end, rating as the loader's sort key); `teams` in
// record order with handles (team id << 14 | index) and classes (national, non_club). `file_rosters`: Team.bin id -> player ids
// (PlayerAssignment order). Writes each club's roster (player indices: the file roster), leaves the national rosters empty, and sets
// team0, loan_owner, loan_end, club164 and the loan bit (f14a bit 0):
// - a loaded loan: team0 = club164 = the club holding him, loan_owner = the owner, loan_end = the file end as a date word, loan bit set;
// - other club players: team0 = club164 = their club, loan_owner invalid;
// - no club: team0, club164 and loan_owner invalid.
void build_creation_squads(std::vector<Player>& players, const std::vector<PlayerFile>& files, std::vector<Team>& teams,
                           const std::map<uint32_t, std::vector<uint32_t>>& file_rosters, uint32_t drop_owner = 0);
// drop_owner: Original Lineup, the user club's Team.bin id (team::MlInput::drop_owner); 0 for Club Team Lineup.

// MLTransfer_LoanReturns_Run: every loan whose end is before `season_start` (the game's date order) returns, in record order. The
// player leaves every club roster but his owner's and is appended to the owner's; team0 = the owner, loan_owner = club164 = the club
// he returned from (the first club in record order, not the owner, whose file roster listed him; club164 = the owner when none),
// loan_end none, loan bit clear.
SquadReport return_expired_loans(std::vector<Player>& players, std::vector<Team>& teams, const std::map<uint32_t, std::vector<uint32_t>>& file_rosters,
                                 uint32_t season_start);

}  // namespace pes::ml
