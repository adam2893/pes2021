// Constructor stage K3 (docs/ml-constructor-plan-2026-11-20.md): the club squads and loan fields of a new Master League career, from the
// file rosters and Player.bin loans, through the setup's loan loader and expired-loan returns (team::build_ml_squads: MLSetup_LoadLoans
// 0x14126A8F0, MLTransfer_LoanReturns_Run) run in the creation record order (ml::creation_population). Pure logic on plain data.
//
// Not covered here (left as they are, named provisional by the caller): the other transfer passes of MLSetup_TransferSteps_Run
// (0x140F68300: 0x140F0A230, 0x140F1DEB0, 0x140F31E50, not read), the national squads (emptied by the setup, picked again by a later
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
  size_t loaded = 0, returned = 0;  // loans the loader keeps, and those already expired at the career date
  std::vector<std::pair<uint32_t, uint32_t>> returns;  // (player id, owner Team.bin id) of the expired loans, in the order they run (record order)
};

// `players` and `files` are parallel, in record order (files: Player.bin loan owner and end, rating as the loader's sort key); `teams` in record order with handles (team id << 14 | index) and classes (national,
// non_club). `file_rosters`: Team.bin id -> player ids (PlayerAssignment order). `date`: the career start, decimal YYYYMMDD.
// Writes each club's roster (player indices: the file roster after the loader and returns; a returning player is appended to his owner),
// leaves the national rosters empty, and sets team0, loan_owner, loan_end, club164 and post_draw:
// - on loan: team0 = club164 = the club holding him, loan_owner = the owner, loan_end = the end date word moved to the close of its
//   half-year, post_draw false;
// - returned: team0 = the owner, loan_owner = club164 = the club he returned from;
// - other club players: team0 = club164 = their club, loan_owner invalid;
// - no club: team0, club164 and loan_owner invalid.
SquadReport build_creation_squads(std::vector<Player>& players, const std::vector<PlayerFile>& files, std::vector<Team>& teams,
                                  const std::map<uint32_t, std::vector<uint32_t>>& file_rosters, uint32_t date);

}  // namespace pes::ml
