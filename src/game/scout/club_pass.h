// The CPU agents' creation-day club pass (K9), whole: the window status that opens it (FUN_14150D990 through FUN_140F2EAF0), the search
// (scout/player_search.h), per found player ComAgent_PlanTransfer (0x140F29A50) with its offers, their checks and the fee, then the deal
// flush (FUN_140F30BF0 -> TransferManager_ExecuteDealList -> TransferManager_ExecuteDeal_Mode0) that moves the players before
// Competition_Season_BuildSeason. Read from the decompiles and disassembly of every function named below (2026-11-28; the rules are
// summarised in the comments of club_pass.cpp).
// fidelity: exact by reading on the paths a CPU buyer takes; each branch that needs an unread function (the user club as seller, the
// window-status cases with unread calls, FUN_140F5D270's default plan entry) is reported in ClubPassReport::issues instead of guessed.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "scout/player_search.h"

namespace pes::scout {

// Record fields the offers read that the World does not hold, one per player record (Player.bin through the loader): the stored wage
// (+0x170, Finance_Player_WageValue's first choice) and the stored value (+0x174, Finance_Player_Value's).
struct PassPlayer {
  uint32_t stored_wage = 0;
  uint32_t stored_value = 0;
};

struct ClubPassInput {
  std::vector<TeamSearchFields> teams;  // one per team record, w.teams order
  std::vector<PassPlayer> players;      // one per player record
  uint32_t season_start = 0x0000FFFFu;  // EditData +0x1789474 (the setup's season start)
  bool august_start = false;            // EditData +0x1795D25 (ml::august_start of the user league)
};

struct PassDeal {
  uint32_t player = 0;                  // player index
  uint32_t buyer = 0xFFFFFFFFu, seller = 0xFFFFFFFFu;
  bool loan = false;                    // a transfer offer with a loan end and no contract (move record kind 1)
  uint32_t loan_end = 0x0000FFFFu;
  uint32_t contract_end = 0x0000FFFFu;  // the contract offer's end (none on a loan)
  int32_t wage = 0;
  int32_t fee = 0;
};

struct ClubPassReport {
  int window_status = 0;                // ComAgent_DailyWork's club pass (0x140F2E190, on an in-season day with calendar event 3 or 6, after ComAgent_RenewContracts): the
// same ComAgent_SearchPassClubs and PlanTransfer, with no window-status gate. The deals are only planned (rep.deals, in queue order):
// the agent's queue is flushed later in the day (ComAgent_DailyClubPass), after the layer passes have added theirs.
ClubPassReport run_daily_club_pass(ml::World& w, const ClubPassInput& in, const ml::MlTables& t, pes::competition::Xorshift128& rng);

// FUN_14150D990 at creation (2 runs the pass)
  bool ran = false;
  std::vector<ClubSearch> searches;     // the search's clubs with results
  std::vector<PassDeal> deals;          // accepted, in queue order (the order they are executed in)
  size_t planned = 0;                   // PlanTransfer calls
  std::vector<std::string> issues;      // unread branches met; the World is not trustworthy when non-empty
};

// The pass on the World at the end of the creation job (today's date w.date), drawing from `rng` as the game does, then the deals
// executed on `w` in queue order. Rating tables from t.rating.
ClubPassReport run_creation_club_pass(ml::World& w, const ClubPassInput& in, const ml::MlTables& t, pes::competition::Xorshift128& rng);

// ComAgent_DailyWork's club pass (0x140F2E190, on an in-season day with calendar event 3 or 6, after ComAgent_RenewContracts): the
// same ComAgent_SearchPassClubs and PlanTransfer, with no window-status gate. The deals are only planned (rep.deals, in queue order):
// the agent's queue is flushed later in the day (ComAgent_DailyClubPass), after the layer passes have added theirs.
ClubPassReport run_daily_club_pass(ml::World& w, const ClubPassInput& in, const ml::MlTables& t, pes::competition::Xorshift128& rng);

// FUN_14150D990 at creation in game kind 9 (no match in the day table yet, +0x1789480 = 0, +0x17B5788 = 0): today's calendar events
// in slot order through its switch until one gives 2, then 2 becomes 1 when the August-start flag is set. Cases that need an unread
// function add an issue and give 0.
int creation_window_status(const ml::World& w, const ClubPassInput& in, std::vector<std::string>* issues);

}  // namespace pes::scout
