// A7 stage 2b: the user club's contract renewal requests and their automatic acceptance (docs/a7-renewals-criteria-2026-12-08.md sections
// 1, 4, 5; reading notes private-reference/t7/a7/notes.md "Session 100 reads" to "Session 101: probe 97"). fidelity: exact for the trigger,
// counts, the creator's draws and the end dates on probes 51 / 95 / 97 (tests/game/user_renewal_test.cpp); wage and the record writes are
// static readings only.
//
// What runs, per calendar day (MlOptions::user_renewals):
//   calendar event 6 (1 January): renewal_daily_first. The user squad's contracts that end within 365 days are scored and, unless skipped,
//     either requested (entry state 1: the renewal creator draws, the request is committed to tracker list 2, the player answers 3 with no
//     draw) or marked (entry state 2). The request carries two rounds {kind 1, today, today} and {kind 2, today, next window end}.
//   the tracker step (user_tracker.h) as before: nothing closes a list-2 request before its second round's date B.
//   calendar event 5 or 8 (31 August / 31 January), gates 0: renewal_accept_day accepts every open list-2 request the same day: status 4,
//     entry state reset, the contract's end and wage written to the player. The station step then makes it status 5.
//
// Not ported (fail closed, never invented): the UI renewal (a3 = 0 runs in unit tests only), the user's own answers, the acceptance
// probability model of ComAgent_AnswerOffer (not on this path), the offer value (Finance_Player_OfferValue: unread; its only consumer here is
// record +0x144 bit 30, not held), and the options' consumers (values kept on the contract).
#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/user_tracker.h"
#include "scout/club_plan.h"

namespace pes::ml {

constexpr int kEventRenewals = 6;       // the 1 January calendar event that triggers the requests
constexpr int kEventSummerWindowEnd = 5;
constexpr int kEventWinterWindowEnd = 8;
constexpr int kEventSummerWindowStart = 3;  // Calendar_TransferWindowOpen: event 3 started and 5 not passed, or 6 started and 8 not passed
constexpr int kEventWinterWindowStart = 6;
constexpr uint8_t kEntryRequested = 1;  // tracker entry state: renewal requested
constexpr uint8_t kEntryRefused = 2;    // tracker entry state: the club's condition failed
constexpr uint8_t kEntryNoRenewal = 3;  // tracker entry state: the manager refuses to renew (ml/user_commands.h refuse_renewal)
constexpr int kRenewalScoreOpen = -20;  // a request opens when the score is above this (or the squad is small)
constexpr size_t kRenewalSmallSquad = 11;  // team rating byte (+1060 bits 16-22 = the squad count) at or under this opens a request
// Option kinds in the creator's order.
constexpr std::array<int, 4> kRenewalOptionOrder = {0, 2, 1, 3};

// The renewal creator's result (the PlayerContract payload without the offer value, which is unread).
struct RenewalOffer {
  int32_t wage = 0;
  uint32_t end = kDateInvalid;
  std::array<int32_t, 4> options{};  // by option kind
  std::array<bool, 4> hit{};         // by option kind
};

// sub_14156FC10 (probable): the player's class, club and position terms clamped to 0..9, 0 for a state-6 record. The renewal score's term; the
// player-event club pick (ml/player_event_pick.h) compares it with the club plan's tier.
int renewal_player_class_term(const World& w, const DevelopmentTables& t, uint32_t idx);
// 0x140EE7740(player, 2) with 0x140EE77D0: the preferred contract term in years.
int renewal_term(int age, int state_nibble);
// p = max(0, 5 x (18 - rA - rB)): the option's chance (percent) from the player's two ranks in the squad.
int renewal_hit_chance(int rank_a, int rank_b);
// The option value for a hit: trunc(base / 10000.0f x wage) in float, clamped. base 10 / 20 / 30 / 30 for kind 0..3 plus `extra`
// (automatic: 1 + Below(10); UI: 10). 0 for another kind.
int32_t renewal_option_value(int kind, int extra, int32_t wage);
// Calendar_NextContractWindowEnd (0x14156F080): of the event 5 and 8 dates in the date's year the first after the date, else the earlier
// one's month and day a year on. nullopt when the World holds neither event.
std::optional<uint32_t> next_contract_window_end(const World& w, uint32_t date);
// ComAgent_DailyWorkGate's first-window branch (0x141571900): with EditData +0x1789488 set (ML General Settings "1st window
// transfers" Enabled) true; clear (Disabled): true only when `date` is after Calendar_NextContractWindowEnd(+0x178946C, the season's
// first day; an invalid date means today). nullopt when the World holds neither event 5 nor 8.
std::optional<bool> first_window_open(const World& w, uint32_t date);
// Calendar_NextWindowStart (0x14156F330): the same scheme over events 3 and 6 (decompile identical to 0x14156F080 but for the event ids,
// session 105; probable).
std::optional<uint32_t> next_window_start(const World& w, uint32_t date);
// The creator's end date (sub_14156CCD0): event 5's month and day in today's ML season, year + term, one more when the event has passed
// this season. nullopt when the World holds no event 5 or no season month.
std::optional<uint32_t> renewal_end_date(const World& w, uint32_t player, uint32_t today);
// The same date with the term given: sub_14156CCD0's event-5 date in today's season, + `years`, + 1 when event 5 has passed this season
// (Calendar_EventPassedThisSeason(5, today)). Shared by the renewal creator and the user's transfer offer (ml/user_offer.h).
std::optional<uint32_t> event5_contract_end(const World& w, uint32_t today, int years);

// The DailyStepFirst score 0x140F7F230(player, club); `plan` is the club's plan (club_plan.h). A player without a squad-meter entry gets
// MLSquadMeter_Value (ml/squad_meter.h meter_value; guess: the setup's club-icon phase is read as development phase 0x12).
int renewal_score(const World& w, const MlTables& t, const pes::scout::ClubPlan& plan, uint32_t player, const Team& club);

// The renewal option probability of one option kind (0x14156BFD0 / 0x141571050 / 0x14156D1D0 / 0x14156C620 for kinds 0 / 1 / 2 / 3):
// p = max(0, 5 x (18 - rA - rB)) ranked inside `club`'s roster (the player appended when absent), with the kind-2 line and kind-3 position
// gates. No draw. Shared by the renewal creator and the CPU counter's bonus choice (ml/user_answer, sub_140F31280).
int renewal_option_chance(const World& w, const DevelopmentTables& t, const Team& club, uint32_t player, int kind);

// UserClubTracker renewal creator 0x140EFFCD0. `ui_options` null: automatic (a3 = 1): one Below(100) per option in kRenewalOptionOrder,
// unconditional, and a Below(10) after each hit. Non-null: the UI path (a3 = 0): no draw, an option hits when the entry is set, base + 10.
// nullopt, with no draw, when the end date is not computable.
std::optional<RenewalOffer> create_renewal(const World& w, const DevelopmentTables& t, const Team& club, uint32_t player, uint32_t today,
                                           const std::array<bool, 4>* ui_options, pes::competition::Xorshift128& rng);

struct RenewalStats {
  size_t candidates = 0, requests = 0, marked = 0;
  std::array<size_t, 4> option_hits{};  // by option kind
  std::vector<uint32_t> requested;      // player indices, request order
  std::vector<std::pair<uint32_t, int>> scores;  // {player, score} of every scored candidate
};

// Drops the tracker entries of players that left the user squad (MLUser_OnPlayerLeaves resets the entry). guess: done once a day here
// instead of at each departure.
void renewal_prune_entries(World& w);
// UserClubTracker_DailyStepFirst (0x140F05E60) for `today`, which must be a calendar event-6 day (not checked here). Issues the step could
// not run are appended to `issues`.
void renewal_daily_first(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
                         std::vector<std::string>* issues, RenewalStats* stats = nullptr);
// 0x140EEDD80 (the creator's wage and ComAgent_RenewalWageTerm's reference): a state-6 record's stored wage, else MLSetup_PlayerWage(player,
// club).
int32_t renewal_reference_wage(const World& w, const DevelopmentTables& t, uint32_t player, uint32_t club);
// A registered PlayerContract of a player with a tracker entry (entries not known: of a player of the user squad): what accept_renewal_contract takes.
bool renewal_acceptable(const World& w, uint16_t id);
// One accepted renewal contract: UserClub_AnswerNegotiation(id, list 2) and SdComponent_PostDeal_B(2) as the automatic acceptance runs
// them (status 4, the entry reset, UserFinance_CommitAnswer, the record's end and wage the same day). False, nothing changed: not a
// registered PlayerContract of a player with a tracker entry. Shared by renewal_accept_day and the menu accept (ml/user_commands.h).
bool accept_renewal_contract(World& w, uint16_t id, uint32_t today, DealsReport* r, std::vector<std::string>* issues);
// UserClubTracker_AcceptRenewals (0x140F04540) for `today`: a no-op unless today has calendar event 5 or 8 and both gate fields are 0.
void renewal_accept_day(World& w, uint32_t today, DealsReport* r, std::vector<std::string>* issues);
// True when `date`'s day-table row holds calendar event `type` (the current year's table).
bool day_has_event(const World& w, uint32_t date, int type);

}  // namespace pes::ml
