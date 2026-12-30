// A7 path U1: the user club's offer for a player of a CPU club, built and submitted (UserClub_DispatchCommand 0x140EE13C0 cases 0xB /
// 0x13 transfer, 0xD short loan, 0xC loan). Criteria: docs/a7-path-u1-criteria-2026-12-10.md; reading: private-reference/t7/a7/notes.md
// "Session 107" (all sections); FINDINGS "session 107". fidelity: behavioural, static (probable; Windows asm with PS4 twins for the fee,
// cap, wage, buy-out, offer value and its bonus), with the probe 98 Davies offer as the game vector (tests/game/user_offer_test.cpp).
//
// What a command does, in the game's order, all in one call and with no draw:
//   1. UserClub_BuildOfferDraft (0x140EFEDB0): the contracts, in draft order (transfer: TeamContract with a ResellOption, then a
//      PlayerContract with four bonus options of value 0; loan: the BuyOutOption's held PlayerContract, then the TeamContract holding the
//      option (probe 102 order); a waived fee drops the TeamContract and, for a loan, everything). A7 path L: the command's buy-out terms
//      stand for the UI editor's commit.
//   2. UserClubTracker_SubmitDraft (0x140F0B060, a2 = 0): the option prune (UserClubTracker_PruneDraftOptions 0x140F07DB0, U2e: the
//      value-0 bonus options and the default ResellOption are removed, so the committed contracts hold no option unless the user gave one;
//      probe 101; path L: a BuyOutOption not enabled or of value 0 is removed with its held PlayerContract, probe 100 / 102), the list
//      (UserClubTracker_SubmitListChoice), each contract registered (status 1)
//      with its own negotiation of one round {kind 1, today, UserOffer_RoundDeadline(today)}, one new slot appended to the list, 0x10C0005
//      per contract (reported), and for list 0 the offer-table entry (UserClubTracker_OfferTableAdd).
//   3. Each negotiation goes to the CPU agent (U2a, ml/user_answer.h): answered at once when its date B is today, else on B by the day's
//      ComAgent_SendDueNegotiations; a counter-offer is U2c (ml/user_answer.h), the user's next offer U2d (run_user_reoffer below).
//
// Fail closed: a command whose inputs the World does not hold (the scout records, the asking price of a user-squad player, missing
// calendar events) or that this stage does not cover (the user club not the buyer) returns Unsupported before any change. The UI pre-check
// (0x140EE44E0) is not part of this path: the dispatcher does not call it (UI-side eligibility; notes "UI pre-check").
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/offer_terms.h"
#include "competition/league_order.h"
#include "ml/user_tracker.h"
#include "scout/day_calendar.h"

namespace pes::scout { class DayCalendar; }

namespace pes::ml {

constexpr int kCmdOfferTransfer = 0xB;
constexpr int kCmdOfferTransferB = 0x13;  // the dispatcher builds the same draft for 0xB and 0x13
constexpr int kCmdOfferLoan = 0xC;        // builder loan kind 2
constexpr int kCmdOfferShortLoan = 0xD;   // builder loan kind 1
constexpr int kCmdReOffer = 0xF;           // the ids the menu uses for run_user_reoffer (hours on the deadline day, ml/deadline_day.h): lists 0 and 1
constexpr int kCmdRenewalReOffer = 0x10;   // and list 2
constexpr uint32_t kMsgOfferRound = 0x10C0005;      // posted per submitted contract (list 0 / 1)
constexpr uint32_t kMsgOfferRoundList2 = 0x10C0006;

// Transfer_LeagueFeeFactor (FUN_140EEC3A0): the buyer's league regulation +0x310 ((bits 17-25) + (bits 8-16)) / 200. shortcut: both
// fields hold 100 in every regulation of the vanilla data (199 of 199 in probes 62, 62b and 62c), so the factor is 1; the loader's source
// of +0x310 is not read. Shared by the club pass and the user's offer.
float league_fee_factor(const World& w, uint32_t team);

// Transfer_OfferFee (FUN_140EEC060): the fee `buyer` offers `seller` for `player`. 0 for an invalid player or club, or (with `check`, the
// transfer-offer flag) when FUN_141574E90 waives it. Then Finance_Player_Value(ref, 0) x the league factor x FUN_140EEE020's factor from the
// player's entry flags in the seller's plan (FUN_140EE1AC0: `plan_flags`, asked only once the fee is not waived) and the ranking and contract
// terms, x 0.3 for a loan, snapped to the buyer's +0x598 within 10 %, capped at 99,999,900. One implementation for the club pass
// (scout/club_pass.cpp), the player event's valuation and draw gate (ml/player_event_pick.cpp) and the player event's offer (A7 I2b).
int32_t transfer_offer_fee(const World& w, const DevelopmentTables& t, const pes::scout::DayCalendar& cal, uint32_t player, uint32_t buyer, uint32_t seller,
                           bool loan, bool check, uint32_t today, const std::function<uint32_t()>& plan_flags, std::vector<std::string>& issues);

// Player_GetPositionRatingByRef(ref, 0xD, condition 2) as a byte (the offer value's C term, ComAgent_ScoutedFloor).
int offer_rating13(const World& w, const DevelopmentTables& t, uint32_t player);

// 0x140EE7740(player, 0) -> 0x140EE7870: state nibble 3 -> 2; age <= 23 -> 1, <= 29 -> 2, else 1.
int offer_term_years(int age, int state_nibble);

// Calendar_LoanEndDate (0x14156D830, asm): n 0 -> nullopt-free Date_Invalid; A / B = the event 24 / 25 month and day in `date`'s year, a year
// on when before `date`; odd n -> the earlier of A and B, even n -> the later one a year back; then + n / 2 years. nullopt when the World
// holds neither event.
std::optional<uint32_t> loan_end_date(const World& w, int n, uint32_t date);

// UserOffer_RoundDeadline (0x140F02110): date + 3 days; when that is not after Calendar_SeasonEndOf(date): the window open on `date` ->
// at most Calendar_NextContractWindowEnd(date - 1 day); closed -> forward day by day to the first day whose Calendar_TransferWindowStatus
// is 2. nullopt (with an issue) when the window end is not computable or no status-2 day comes within 366 days (the game has no bound).
std::optional<uint32_t> offer_round_deadline(const World& w, const scout::DayCalendar& cal, uint32_t date, std::vector<std::string>& issues);

// UserOffer_IsScoutedPlayer (0x140EE9800): the player is in a slot of one of the three scout records (World::scout), else the offer table's
// entry for him has its flag. The caller must have checked that World::scout is held.
bool offer_scouted(const World& w, uint32_t player);

// Finance_Player_OfferValueBonus (0x141566D30) and Finance_Player_OfferValue (0x141566BB0) for `team` (a handle, invalid allowed).
int offer_value_bonus(const World& w, const MlTables& t, uint32_t player, uint32_t team);
int32_t offer_value(const World& w, const MlTables& t, uint32_t player, uint32_t team);

// The PlayerContract wage (0x140EEDD80): state nibble 6 -> the record's wage (+0x15C), else MLSetup_PlayerWage(player, buyer).
int32_t offer_wage(const World& w, const DevelopmentTables& t, uint32_t player, uint32_t buyer);

// UserOffer_FeeCap (0x140EEBDC0) and UserOffer_TransferFee (0x140EEDDD0). A user-squad player not on loan: his live tracker entry's offer
// value (A7 I2a-0), else the value branch; nullopt when the entries are unknown (a World loaded from a dump).
std::optional<int32_t> offer_fee_cap(const World& w, const MlTables& t, uint32_t player, uint32_t team);
std::optional<int32_t> offer_transfer_fee(const World& w, const MlTables& t, const scout::DayCalendar& cal, uint32_t player, uint32_t buyer,
                                          uint32_t seller, bool loan, bool short_loan, uint32_t today, std::vector<std::string>& issues);

// The terms are the offer screen's edits; unset: the builder's draft. A transfer takes every term but the loan's, a loan the fee (its end is the command's) and
// the option to buy. The option (its enable byte +2 = `buyout`) not enabled (the default) or of value 0: the submit's prune removes it with its held
// PlayerContract (probe 100); enabled: both are registered, the PlayerContract first (probe 102).
struct OfferCommand : OfferTerms {
  int id = 0;                  // kCmdOffer*
  uint32_t player = 0;         // command +4: the player ref's record index ...
  uint32_t player_id = 0;      // ... and its id (Player::id30); a ref that does not name the record is refused (Invalid)
  uint32_t buyer = 0xFFFFFFFFu;   // command +12
  uint32_t seller = 0xFFFFFFFFu;  // command +16
  // The emergency signing's offer (0x140F034D0): the rounds end today, the agent agrees at once, no offer-table entry.
  bool emergency = false;
};

struct OfferReport {
  enum class Result { Done, Invalid, Unsupported } result = Result::Invalid;
  int list = 3;                      // the list the draft went to (3: nothing submitted)
  std::vector<uint16_t> contracts;   // station ids, draft order
  uint32_t deadline = kDateInvalid;  // the rounds' date B
  std::vector<std::string> issues;
};

// Uses w.date as today. Draws only through deliver_negotiation (an answer due today: one Below(100) per answered contract).
// One user offer command (build, submit, deliver). `rng`: the day's generator for an answer due today (null: queued, reported).
OfferReport run_user_offer(World& w, const MlTables& t, const OfferCommand& cmd, DealsReport* r = nullptr,
                           pes::competition::Xorshift128* rng = nullptr);

// A7 path U2d (docs/a7-path-u2d-criteria-2026-12-11.md 1.2): the user's next offer in the negotiations of one list-0 slot, after the CPU
// answered (a counter, or a status). The game: the draft builder 0x140F006C0 copies each negotiation's last-round contract (status, buyer,
// status date, payload; a loan's BuyOutOption from the latest round that has one, else the ResellOption; all four bonus options), the UI
// edits the terms (not read: the edits are this command's input), and the submit 0x140F0B960 (PS4 0x1277620) prunes the options as
// SubmitDraft does (an option value 0 removes that option; a kept option keeps its fixed flag) and registers each copy with
// status 1, appends {copy, kind 1 (list 1: kind 2, A7 I4b), today, UserOffer_RoundDeadline(today)} to its negotiation in place and posts it (0x10C0005, draft order).
// No draw; the CPU's answer comes through deliver_negotiation (U2a). An unset term keeps the copied value. A fee or an exchange player
// writes both fees as the screen's commit does (0x140B9DA20, 0x140BA07B0; session 146): the first fee is the gross fee; the fee is the gross
// fee, for a transfer at most the release fee (UserOffer_FeeCap), less the exchange player's value and not below 0.
void set_player_terms(Contract& pc, const OfferTerms& o);   // the terms of a contract, where they are set
struct ReOffer : OfferTerms {   // unset: the last round's; a sale has no exchange player, a renewal the player's terms alone
  int list = 0;                 // 0, or 1 (A7 I4 / I4b: a counter-offer on an incoming offer; the user club is the seller; the round is kind 2),
                                // or 2 (session 144: the user's renewal after the player's counter; round kind 1; Invalid after his refusal)
  size_t slot = 0;              // the slot of that list (the tracker's selected slot)
};

// The contracts a new offer or the next round starts from, before the user's terms and the prune: what the offer screen shows when it opens.
struct OfferDraft {
  std::optional<Contract> club, player;   // of a loan the club's alone; its option to buy is always held here
  bool buyout_on = false;                 // whether that option was in the round before
};
// The first offer's (UserClub_BuildOfferDraft 0x140EFEDB0). nullopt + `why`: an input the World does not hold.
std::optional<OfferDraft> offer_draft(const World& w, const MlTables& t, const scout::DayCalendar& cal, const OfferCommand& cmd, std::vector<std::string>& issues, const char*& why);
// The next round's (0x140F006C0): the last round's contracts of the slot, a loan's option from the latest round that has one, else a new one.
std::optional<OfferDraft> reoffer_draft(const World& w, const MlTables& t, const scout::DayCalendar& cal, size_t list, size_t slot, std::vector<std::string>& issues, const char*& why);
// Why the offer screen's list (0x140C7AFD0, kind 11) turns down a player of the club as the one given in exchange. `why` is null when it takes him; `texts`:
// the original's message, one text for each line; none where the port refuses and the original has no words.
struct ExchangeRefusal { const char* why = nullptr; std::vector<uint32_t> texts; };
ExchangeRefusal exchange_refusal(const World& w, uint32_t player);
OfferReport run_user_reoffer(World& w, const MlTables& t, const ReOffer& cmd, DealsReport* r = nullptr,
                             pes::competition::Xorshift128* rng = nullptr);

}  // namespace pes::ml
