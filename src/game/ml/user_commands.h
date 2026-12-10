// A7 path E: the user's commands on the tracker (UserClub_DispatchCommand 0x140EE13C0), the platform-independent entry for the UI,
// scripted tests and headless runs. Criteria and the ordered reading: docs/a7-path-e-criteria-2026-12-09.md; notes "Session 104/105".
// fidelity: behavioural, static (probable; no capture yet, E6 pending).
//
// Command 3 (accept an agreed purchase, tracker list 0): UserClub_AnswerNegotiation on the slot's PlayerContract and TeamContract
// (status 3, the activation date D, UserFinance_CommitAnswer), then SdComponent_PostDeal_B (status 4 with D, competing negotiations
// closed), ContractStation_PostDeal_C (status-4 contracts only) and TransferManager_ExecuteDealList: a deal dated on or before today
// executes now (TransferManager_ExecuteDeal_Mode0, ml::execute_moves), a later one is queued (UserDeals::queued) and run_due_user_deals
// executes it on its date. No funds, squad-size or eligibility check exists on this path (static).
//
// Commands 0xB / 0x13 / 0xC / 0xD: the user's offer for a CPU club's player, built and submitted (ml/user_offer.h, path U1); the CPU
// answer (U2) is not ported and is reported.
//
// Every other command id, and command 3 on a deal this port does not cover (a loan, exchange players, the user club as the seller, the
// 0x10C0009 / ExecuteDeal_B case), returns Unsupported before any change.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/user_tracker.h"

namespace pes::ml {

constexpr int kCmdAcceptPurchase = 3;  // dispatcher case 3: list 0, two contract ids and the slot

struct UserCommand {
  int id = 0;
  uint16_t contract_a = kNoContract;  // command +20 (case 3: answered first)
  uint16_t contract_b = kNoContract;  // command +22
  uint32_t slot = 0;                  // command +24: the tracker slot index
  // Offer commands 0xB / 0x13 / 0xC / 0xD (A7 path U1, ml/user_offer.h): command +4 player ref (record index and id), +12 buyer, +16 seller.
  uint32_t player = 0;
  uint32_t player_id = 0;
  uint32_t buyer = 0xFFFFFFFFu;
  uint32_t seller = 0xFFFFFFFFu;
};

enum class CommandResult {
  Done,         // the command ran (an answer whose round is the user's own proposal is skipped by UserClubTracker_IsOwnProposal, but
                // the dispatcher still runs PostDeal_B: static reading, unverified)
  Invalid,      // unknown slot or contract ids, or a slot that is not an agreed purchase; nothing changes
  Unsupported,  // a path this port has not read (see above); nothing changes
};

struct CommandReport {
  CommandResult result = CommandResult::Invalid;
  uint32_t activation = kDateInvalid;  // D, the status date of the agreed contracts
  bool executed = false;               // the move ran today (else it is queued when Done)
  std::vector<std::string> issues;     // unported effects of the executed path and the reason for Invalid / Unsupported
  std::vector<uint16_t> contracts;     // offer commands: the submitted contracts' station ids, draft order
};

// UserFinance_CommitAnswer (0x140EFD220), the branches with the user club as the buyer and no exchange players: kind 0 reserves the new
// wage (a player not at the club or on loan: pending signing and the headroom change; else the wage commitment += old wage - new wage);
// kind 1 sets the last fee, charges the budget and appends the ledger. Shared by command 3 and the automatic renewal answer.
void commit_answer(World& w, const Contract& c);

// UserClub_DispatchCommand. `r` receives the reported messages (nothing is posted). Uses w.date as today. `rng` is the game generator,
// drawn only when the deal executes today and the player joins the user club (MLUser_Player_InitTraining); null: no training entry is
// made and an issue says so.
CommandReport run_user_command(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r = nullptr,
                               pes::competition::Xorshift128* rng = nullptr);

// TransferManager_RunDueDeals' mode-0 part: each queued deal with a live contract dated on or before `today` executes and leaves the
// queue; a deal with no live contract left is dropped. Runs before the station's daily step.
void run_due_user_deals(World& w, const MlTables& t, uint32_t today, DealsReport* r, std::vector<std::string>* issues,
                        pes::competition::Xorshift128* rng = nullptr);

}  // namespace pes::ml
