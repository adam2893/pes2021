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
// answers through ml/user_answer.h (U2).
//
// A7 path L (docs/a7-path-l-criteria-2026-12-12.md; notes "Session 117" / "Session 118"; fidelity: behavioural, static, probable, with
// probe 102 as the outcome check of one run). Command 3 on a loan: contract_b may be kNoContract (UI_ConfirmUserPurchase answers only the
// loan TeamContract); PostDeal_B gives the contracts held by the slot's loan BuyOutOptions status 4 with an invalid date and
// ContractStation_PostDeal_C leaves them out of the deal, so Mode0 makes a pure loan move (TransferManager_ApplyLoanTerms: the loan bit,
// the loan end, +0x160 the seller). Command 0x12 (UserClub_ExerciseBuyOutOption 0x140EFDCA0): see run_user_command below.
//
// Menu renewal (session 143, docs/a7-menu-renewal-criteria-2026-12-21.md; fidelity: behavioural, static + probes 106 / 109-111). Command
// 0x14 builds the draft with the renewal creator (a3 = 0: the options of the player's current contract, base + 10, no draw), applies the
// user's terms, commits it as U1 does (status 1, list 2, round {kind 1, today, offer_round_deadline}) and posts it to the CPU agent, which
// answers on the round's date with answer kind 2 (ml/user_answer.h). Command 4 accepts the list-2 negotiation whose last round holds
// contract_a (an agreed renewal or the player's counter) with the automatic acceptance's code (status 4, record end and wage the same
// day). The menu calls these tracker functions directly (probes 109-111: return sites 0x140CC44DE and 0x140CC43BC), not the dispatcher;
// the ids are the dispatcher's cases for the same calls. A player who refused (his list-2 negotiation's last contract at status 2) gets
// no new offer: Invalid (the menu offers none, probe 110; how long the lockout lasts is not read: as long as the negotiation is held).
// After the player's counter the next offer is the re-offer (ml/user_offer.h run_user_reoffer, list 2, session 144). Unsupported: a
// second first offer while a list-2 negotiation is held otherwise, and unknown tracker entries.
//
// Every other command id, and command 3 on a deal this port does not cover (a loan deal holding a PlayerContract that no BuyOutOption
// holds, exchange players, the user club as the seller), returns Unsupported before any change. A permanent purchase of a player
// with a registered loan TeamContract for the same player, buyer and seller (PostDeal_B's v105) goes to the mode-1 path: 0x10C0009,
// ExecuteDeal_B's kind-3 move (session 133).
#pragma once
#include <cstdint>
#include <array>
#include <optional>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/offer_terms.h"
#include "ml/user_tracker.h"

namespace pes::scout { class DayCalendar; }

namespace pes::ml {

constexpr int kCmdRelease = 1;         // the menu's "Release" (0x140CC5FB0, 0x140EF8CD0): `player` of the manager's club leaves today for a severance
constexpr int kCmdAcceptOffer = 2;     // dispatcher case 2: list 1, the user's acceptance of a CPU offer (A7 path I, stage I1)
constexpr int kCmdAcceptPurchase = 3;  // dispatcher case 3: list 0, two contract ids and the slot
constexpr int kCmdAcceptRenewal = 4;     // dispatcher case 4: AnswerNegotiation(contract_a, list 2) + PostDeal_B(2): the user accepts a renewal
constexpr int kCmdSignYouth = 5;         // the youth player's menu, "Sign" (0x140CC5A10): UserClub_SignAtOnce for `player`, due tomorrow, on a window's last day at once
constexpr int kCmdRenewalOffer = 0x14;   // dispatcher case 0x14: the renewal creator (a3 = 0) and the commit, for `player`
constexpr int kCmdExerciseBuyOut = 0x12;  // dispatcher case 0x12: UserClub_ExerciseBuyOutOption(contract_a)
// Whether the command settles something at once, so that the budgets' changes are told after it (take_budget_change); an offer does not.
constexpr bool settles(int command) { return command <= kCmdSignYouth || command == kCmdExerciseBuyOut; }
constexpr uint32_t kMsgDealList1 = 0x10C0009;  // SdComponent_PostDeal_A -> station -> TransferManager (mode 1, ExecuteDeal_B)
constexpr uint32_t kMsgUserBuyout = 0x10C0017;  // TransferManager_PostMessage17: a kind-3 move of the user club

struct UserCommand : OfferTerms {   // the terms: of the offer commands and of the renewal offer, else unset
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
  std::vector<uint16_t> contracts;     // offer commands: the submitted contracts' station ids, draft order; exercise: the new TeamContract
};

// UserFinance_CommitAnswer (0x140EFD220), the branches with the user club as the buyer and no exchange players: kind 0 reserves the new
// wage (a player not at the club or on loan: pending signing and the headroom change; else the wage commitment += old wage - new wage);
// kind 1 sets the last fee, charges the budget and appends the ledger. Shared by command 3 and the automatic renewal answer.
void commit_answer(World& w, const Contract& c);

// UserClub_DispatchCommand. `r` receives the reported messages (nothing is posted). Uses w.date as today. `rng` is the game generator,
// drawn only when the deal executes today and the player joins the user club (MLUser_Player_InitTraining); null: no training entry is
// made and an issue says so.
//
// Command 0x12, the exercise of a loan's buy-out (contract_a = the loan TeamContract): Invalid without change unless the contract is a
// registered TeamContract with a loan date, the user club the buyer, the player in the user squad and a BuyOutOption. Then the option's
// payload byte +0x10 is set (0x140F79190, before its test), a new TeamContract (buyer, player, seller copied; both fees = the option value;
// no loan date) is registered with status 1 and a new list-0 slot holds {new TC round, held PC round}, each {kind 1, today, today}; the
// new TC's negotiation goes to the seller's agent at once (0x10C0005), whose ComAgent_AnswerGuard reads the negotiation's +24 contract =
// the loan TeamContract and accepts without a draw. Accepted (status 3): SdComponent_PostDeal_A (status 4 + the activation date +
// UserFinance_CommitAnswer per contract) and 0x10C0009: due today -> ExecuteDeal_B (ml::execute_buyout), else the mode-1 queue
// (UserDeals::queued_b). Port-only fail-closed states (Unsupported, no change): the held PlayerContract not registered, the loan contract
// not yet in force (status 5) or still named by a tracker slot (the game's squad entry after the move is not ported, so the port's contract
// ids differ from the game's: probe 102 exercised the re-registered id), another negotiation whose TeamContract has the same seller (the
// answer's AddNegotiation would land there), no generator, or the answer's round date not computable.
CommandReport run_user_command(World& w, const MlTables& t, const UserCommand& cmd, DealsReport* r = nullptr,
                               pes::competition::Xorshift128* rng = nullptr);

// UserClub_EmergencySigning (0x140EF8E30), at the end of the user club's handler for every player who leaves it (sale, exchange, end of a loan,
// retirement, end of a contract; not a buy-out): with fewer than 11 players not on loan and fewer than 40 in all, the club signs the best
// player without a club of the leaver's position group at once, a youth player (state 3) before a released one (state 2). The game writes the offer
// itself (0x140F034D0), the agent agrees without a draw, the deal runs today (the joiner's training draws); one kEmergencySigning notice while
// none lives, also when nobody is found. Returns the player signed. fidelity: static (no capture shows such a club).
std::optional<uint32_t> emergency_signing(World& w, const MlTables& t, uint32_t leaver, pes::competition::Xorshift128& rng,
                                          std::vector<std::string>& issues, DealsReport* r = nullptr);

// TransferManager_RunDueDeals' mode-0 and mode-1 parts, in that order (0x140F17160): each queued deal with a live contract dated on or
// before `today` executes (Mode0, or ExecuteDeal_B for the mode-1 queue) and leaves the queue; a deal with no live contract left is
// dropped. Runs before the station's daily step.
void run_due_user_deals(World& w, const MlTables& t, uint32_t today, DealsReport* r, std::vector<std::string>* issues,
                        pes::competition::Xorshift128* rng = nullptr);

// "End negotiations" (A7 closure, session 133): the UI action 0x140CC34B0, called by the negotiation screens 0x140CC19D0 (list 0 or 1 by
// screen mode, or list 2) and 0x140CC6660 (list 2 once FUN_140EE44E0 returns 1, not read: the caller decides). It is not a dispatcher
// command: it calls UserClubTracker_CloseSlot(tracker, list, index, 0) between the sale object's agent broadcasts (slots 8 and 18, not
// modelled), so each closed negotiation's contracts are released tomorrow (close_slot / on_slot_closed's deferral, today_flag 0).
// Invalid (nothing changes) when the list or index is out of range, as CloseSlot returns 0 then; an empty slot is closed with no effect.
CommandReport end_negotiations(World& w, size_t list, size_t index, DealsReport* r = nullptr);

// "Don't renegotiate" (the menu's rows 27 and 28 through 0x140CC4510; UserClubTracker 0x140F08F10): the manager takes his waiting new terms
// back and the club's or player's last word stands again (withdraw_last_round for each negotiation of the slot whose last round is his own).
// Talks with nothing but his first offers are closed today. Invalid as by end_negotiations. Static.
CommandReport withdraw_new_terms(World& w, size_t list, size_t index, DealsReport* r = nullptr);

// "Refuse the contract renewal" (0x140CC19D0, its dialog 0x15) on slot `index` of list 2: the player's entry state becomes kEntryNoRenewal (no offer of
// the daily events, no better terms asked), he leaves both lists, and the talks end as by end_negotiations. Static.
CommandReport refuse_renewal(World& w, size_t index, DealsReport* r = nullptr);
// The draft of the user's renewal offer (0x140EFFCD0, a3 = 0; no draw), of a player with a tracker entry. nullopt: no event 5 or season month.
std::optional<Contract> renewal_draft(const World& w, const MlTables& t, uint32_t player);
void rule_out_renewal(World& w, uint32_t player);   // the same without talks

// The messages of these actions (messages.h kPurchaseAccepted .. kTalksEndedByUser) are the negotiation screen's (0x140CC19D0), stored just before the
// action: commands 3, 2 and 4, and end_negotiations. The bulk answer 0x140B865F0 (the sales chosen on the squad screen) stores kSaleAccepted after its
// answer instead; the port has one sale command, so there kSaleAccepted always comes first.

// The boxes of the squad screen's list window, stored when it closes (0x140B6F170): "refuse all" (the game's text), which clears the others;
// transfer list; "only accept offers that exceed the market price"; loan list. The lists are record +0x148 bits 17 and 18, the other two
// UserDeals::offer_policy. A player who is transfer-listed afterwards posts kTransferListed, changed or not. Invalid: not a player of the user club.
struct PlayerListing {
  bool refuse_all = false;
  bool transfer = false;
  bool above_value = false;
  bool loan = false;
};
CommandReport set_player_listing(World& w, uint32_t player, const PlayerListing& boxes);

// sub_140EE6B70: how often the talks of a slot went back and forth, from its negotiation with the most rounds (the first of equals): half its
// rounds, without the one the talks began with unless the other club began them (list 1).
uint16_t counter_rounds(const TrackerSlot& slot, size_t list);

// sub_140EE9050 (player, 0) (session 130, probable): a player not of the user club: true unless on loan (+0x14A bit 0). A user-club
// player: the first mode-0 queued deal (TransferManager +0xA0 member, sub_140F16C50 / 0x140F114A0: a live contract whose player it is);
// none -> false; else the deal's first live TeamContract decides (no loan date -> true, a loan date -> false), true when it has none.
// Only argument 0 is ported (the sweep's).
bool player_not_loan_bound(const World& w, uint32_t player);

// UserClubTracker_SweepWakeDate (0x140F05840; session 130, probable): from ML_DayDriver (MLDay_TrackerComponentsStep 0x140F67E10), only
// while the August-start flag is clear. When the transfer window is open today: v = today + 365 days; over lists 0, 1, 2, every slot and
// negotiation, the last round (0x140ADF6F0): skipped when its contract is live at status 4, or in list 2 when player_not_loan_bound(the
// round's contract player); else a round of kind (list 1 ? 2 : 1) dated (+0x10, Round::date_b) after today and before v gives v.
// World::user_wake_date = v. A list-2 round whose contract is gone has no player to test: reported, and the round is not taken.
void sweep_wake_date(World& w, const scout::DayCalendar& cal, std::vector<std::string>* issues);

}  // namespace pes::ml
