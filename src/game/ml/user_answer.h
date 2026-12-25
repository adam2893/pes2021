// A7 path U2a: the CPU's answers to the user club's offers (criteria docs/a7-path-u2a-criteria-2026-12-11.md; reads FINDINGS sessions
// 109 to 111, private-reference/t7/a7/notes.md "Session 109" to "Session 111"). fidelity: behavioural, static (probable).
//
// The game, in order:
//   1. Delivery (ComAgent_OnRoundKind1 0x140F95DB0, per posted round of kind 1): status 1, 2 or 4 -> sent at once when the round's date B is
//      today, else queued on the agent list of the contract's kind (World::deals.agent_lists), in post order.
//      A7 I4b: a round of kind 2 (the user's list-1 re-offer, ComAgent_RunDealStep 0x140F95A80, status 1 only) is sent / queued the same way
//      with stage = contract kind + 2 (agent list 2 / 3); the stage drives the status 3 / 4 excluded test of step 3.
//   2. ComAgent_SendDueNegotiations (0x140F94460): lists 0..3 in order, each in queue order; an entry whose B is invalid or not after today
//      is sent and erased in place. On a shared deadline day every PlayerContract is answered before every TeamContract.
//   3. ComAgent_SendNegotiation (0x140F94600): the last round's contract must be registered; status 1 -> ComAgent_AnswerOffer; then 2 ->
//      post 2; 3 / 4 -> post 3 (not for a round of kind 2 at stages 0..1); 1 -> a counter-offer (U2c, docs/a7-path-u2c-criteria-2026-12-11.md):
//      sub_140F289E0 copies the offer and draws its new fee or wage once; PostNegotiationToStation(1) registers the copy with status 1 and
//      appends the round {counter, kind 2, today, RoundDeadline}; the offer keeps status 1.
//   4. ComAgent_AnswerOffer (0x140F2E780 = PS4 0x1218810): Offer_Check's user branch -> 2; AnswerAgreesNibble3 -> 3; AnswerGuard -> 3; rounds
//      index > 3 -> 2; then the chance (ml/accept_chance.h), exactly one Below(100), AnswerFromChance, and for r == 1
//      ComAgent_AnswerStepCounterOrDecide (0x140F27A90, no draw).
//   5. ComAgent_PostNegotiationToStation (0x140F96DF0): the status on the last round's contract, a new round {same contract, kind 2,
//      today, ComAgent_RoundDeadline}, and the negotiation reaches the user tracker (UserClubTracker_AddNegotiation, replace in place).
//
// Later rounds (U2d, docs/a7-path-u2d-criteria-2026-12-11.md): the previous round's contract enters the player's option terms and caps the
// counter; the club's chance takes none; many = more than two rounds.
//
// Fail closed: a negotiation the port cannot answer (an input the World does not hold, exchange players, a previous contract no longer
// registered, path I or T7) is erased from the agent list as the game erases it, nothing is drawn or posted, and the report says so. That and a counter-offer
// the port does not cover (answer kind other than 0 / 1, an uncomputable cap) set UserDeals::first_unsupported once: from there the World's
// RNG and negotiation state are not the game's. Nothing is drawn twice for one entry, and nothing executes (path E stays the user's).
#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/user_tracker.h"

namespace pes::ml {

// ComAgent_Offer_Check (0x140F2C750) in game kind 9 with the user club as buyer or seller (its own branch, notes "Session 123"): refused
// when the player is unsignable (ComAgent_Player_Unsignable), or a TeamContract holds a BuyOut option (option kind 6) and the player's
// age + 1 is 45 or more. Exchange players are not covered (callers with exchange players fail closed). No draw. Shared by the CPU
// answer (step a below) and the player-event generator (A7 I2b).
bool user_offer_check_refuses(const Player& p, bool team_with_buyout);

// Provisional (criteria section 4): the round date of a posted answer. ComAgent_RoundDeadline (0x140F93B00) for a round of kind 2 and the
// user club as buyer: today on a day with calendar event 5 or 8, else Calendar_NextContractWindowEnd(today); ComAgent_RoundUsesWindowEnd's
// vtable +0x58 answer for the user club is not read (probable from probes 96 / 97 and 100). nullopt when the events are missing.
std::optional<uint32_t> answer_round_deadline(const World& w, uint32_t today);
// ComAgent_RoundDeadline (0x140F93B00) for a round of `round_kind` on contract `c` posted on `today` (A7 I3b): today on a day with calendar
// event 5 or 8; else the next contract-window end when round_uses_window_end holds, else today. nullopt when that window end is needed
// and events 5 / 8 are missing.
std::optional<uint32_t> round_deadline(const World& w, uint32_t today, uint8_t round_kind, const Contract& c);
// Provisional (criteria section 4): the PlayerSearch sale object exists in Master League (probe 100's answers were posted). Without it
// the game posts nothing.
bool sale_object_present(const World& w);

// One posted round of a user offer (the U1 submit, in post order). `rng` null: an answer due today is queued instead (reported).
// `anchor`: the negotiation's +24 contract for ComAgent_AnswerGuard, used only by an answer sent at once (path L's exercise; shortcut: the
// handle is not stored in Negotiation, so a queued or later answer of that negotiation uses the round's contract, upgrade if a producer
// other than the exercise needs it). `agreed`: the agent's order to agree (+0xAE8 = 2, 0x140EEAB10), which the emergency signing gives for
// its own offer; read by an answer sent at once.
void deliver_negotiation(World& w, const MlTables& t, const Negotiation& n, uint32_t today, pes::competition::Xorshift128* rng,
                         DealsReport* r, std::vector<std::string>* issues, const Contract* anchor = nullptr, bool agreed = false);
// ComAgent_SendDueNegotiations for `today`.
void send_due_negotiations(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128& rng, DealsReport* r,
                           std::vector<std::string>* issues);
bool agent_lists_empty(const UserDeals& d);
// The counter-offer's draw ranges (sub_140F289E0 by contract class, answer kind k, chance c, hit, many): the draw uses (lo, hi), or
// (lo2, hi2) when `flag` is set and the contract holds the chosen bonus option. nullopt: no table read for that class and k.
struct CounterFactors { float lo = 0, hi = 0; bool flag = false; float lo2 = 0, hi2 = 0; };
// Answer kind 2 (the renewal, player contracts): by `score` (ComAgent_NegotiationRenewalScore) as well.
std::optional<CounterFactors> counter_factors(bool team, int k, int c, bool hit, bool many, int score = 0);
// One counter draw: v x (Below(trunc(hi x 100) - trunc(lo x 100)) + trunc(lo x 100)) / 100 in single precision, truncated.
int32_t counter_scale(int32_t v, float lo, float hi, pes::competition::Xorshift128& rng);
// ComAgent_AnswerFromChance (0x140F2C2C0): 0 yes, 1 the counter step, 2 refused. `many`: more than two rounds (kind 0 only). Kind 2 (the
// user's renewal, negotiation word +0 == 1): threshold 80, or 70 when `score` (ComAgent_NegotiationRenewalScore) is below -20.
int answer_from_chance(int k, bool hit, int p, bool many, int score = 0);

}  // namespace pes::ml
