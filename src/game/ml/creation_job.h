// The Master League creation job that runs after Competition_MLSetup_Run returns and before BuildSeason (FUN_1412F2EA0, on its own job
// thread; probe 65c: its draws are the only ones between the two, 6 in an Arsenal career). Game kind 9:
//   1. FUN_1412F2FE0 -> Finance_ResetClubWithBudgets -> Finance_InitClub(user club, reset budgets): one Below(21) that varies the season
//      figure season_a; season_b is stored without a draw (finance.h season_a, season_b, season_vary).
//   2. FUN_140FA9350: the coach picks. The pool is the ML coach component's records (SpecialPlayerList 8 = ML_COACH_LEGEND, then list 7 =
//      ML_COACH, each in id order); the pick leaves out the user's coach and every list-8 coach, sorts the rest oldest first (MSVC std::sort,
//      competition::msvc_sort), takes the front for slots 2 and 5 of two runtime tables, shuffles what is left (Random_ShuffleMsvc's rule,
//      one Next per element after the first) and takes the front for slot 6.
// fidelity: exact for the draws (probe 65b's seed: the constructor's generator after this step equals the S0 probe 65b logged). The picks
// themselves are not compared with a capture (the runtime tables are not captured after the step); their meaning is not established.
#pragma once
#include <array>
#include <cstdint>
#include <set>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"

namespace pes::ml {

struct CoachFile {
  uint32_t id = 0;
  int age = 0;  // Player_GetField 0x2D (Player.bin bits 408..413 + 15)
  int cls = 0;  // field 0x30: "Choose Your Appearance" lists the higher ones first, then by id (0x140B4AB40)
  int country = 0;
};

struct CoachPool {
  std::vector<CoachFile> records;    // the component's records in order: list 8 (legends) then list 7, each by id
  std::set<uint32_t> legends;    // SpecialPlayerList 8 (SpecialPlayerAssignment kind 9, ML_COACH_LEGEND)
};

struct CoachPicks {
  // runtime block +0x39A8F8 (table a) and +0x39A978 (table b): coach id per slot kind (0 = not written). The game writes a slot only when
  // FUN_1414E1BF0(kind) holds (not read); the picks are recorded as the selection makes them.
  std::array<uint32_t, 8> a{}, b{};
};

struct CreationJob {
  int32_t season_a = 0, season_b = 0;  // Finance_InitClub's values for the user club
  CoachPicks picks;
  size_t shuffled = 0;                 // coaches left for the shuffle
};

// user_coach: the career's coach (EditData +0x17B54D4, a creation setting; 0 = none). rank_pos: the user club's club-ranking entry +4
// (-1 none); fans: Club_FanCount of the user club as the job sees it (Finance_SeasonValue calls it on the squad of the moment).
CreationJob run_creation_job(const CoachPool& pool, uint32_t user_coach, int rank_pos, uint32_t fans, pes::competition::Xorshift128& rng);

// Finance_ResetClubWithBudgets' writes to the user-club finance block (EditData +0x16ECBF4), in the game's order: FUN_14133CCE0 clears it
// (budgets, snapshot, headroom, season figures, items, expense, destinations, the 300 competition records free, last fee, wage
// commitment, the ledger and the pending signings free), Finance_InitClub stores
// the job's season figures and today's date (Date_Today), and FUN_141569810 sets the destinations (1, 1, 1, 1, 0, 0) and the expense's (1).
// The budgets are Finance_InitBudgets' (finance.h user_budgets), set by the caller. Fields outside the block are not touched (fans, rank,
// level, objectives); the host-model fields (step, attendance) are left at their creation value, nothing booked.
void reset_club_finance(World::Finance& f, const CreationJob& job, uint32_t today);

// Not the job: the setup's owner-objective reset (FUN_14132E0D0, from Competition_MLSetup_BuildRankings in game kind 9, before the loan
// returns). Records 0..88 (EditData +0x1818404, 0x2C each) are cleared by FUN_14132DA50 (state 0); records 1..88 then take their flag
// byte (+0x24) from the objective definition table (0x1434C4650, 0x38 per id, entry +0x10), which the static initializer FUN_1401D9720
// fills: 1 for ids 0..40, 2 for ids 41..54, 0 for ids 55..88. Record 0 keeps the cleared flag (0). Records 89..99 are not written.
// The record's other words (dates, team, ids, the definition's bit fields) have no World field.
void reset_owner_objectives(OwnerObjectives& obj);

}  // namespace pes::ml
