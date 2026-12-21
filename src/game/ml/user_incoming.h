// A7 path I, stage I1: a CPU club's offer for a player of the user club, as the user club receives it (criteria
// docs/a7-path-i-criteria-2026-12-12.md; reading private-reference/t7/a7/notes.md "Session 119"). fidelity: behavioural, static (probable)
// plus probe 101's one run for the deadline and the absence of a CPU answer.
//
// The game, in order:
//   1. PlayerEvent_DailyStep_ML (0x140F2F350) builds and registers the offer's contracts for a matured player event and queues them on the
//      agent's deal queue (stage I2, not ported: the caller supplies the terms).
//   2. ComAgent_FlushDeals (0x140F30BF0) posts each queued contract with the round {kind 1, today, ComAgent_RoundDeadline}: the next
//      contract-window end, or today on a calendar event-5/8 day (probe 101: 11 offers created 16/2 to 31/8/2022, all due 31/8/2022).
//   3. The user club's receiver (sub_140FAB0D0, PS4 0x132FE90) hands a kind-1 TeamContract and the PlayerContract to list 1;
//      UserClubTracker_AddNegotiation keeps the TeamContract only (new slot, manager message 46). The PlayerContract stays registered.
//   4. The CPU agent does not answer its own TeamContract (probe 101: all 11 still status 1 with one round on 1/9, before the tracker step
//      closed them), so the TeamContract is not queued on the port's agent lists. The slot lapses through the tracker step (flag D).
//   5. A7 I3b (docs/a7-path-i3b-criteria-2026-12-20.md): the PlayerContract's kind-1 round is due today (ComAgent_RoundUsesWindowEnd has no
//      PlayerContract test in game kind 9), so the agent answers it at once through the shared AnswerOffer. AnswerAgreesNibble3 answers
//      a CPU buyer's PlayerContract 3 with no draw (session 141: probe 107, 8 of 8, 0 Below(100); the vtable +0x50 byte reading). It
//      is status 3 with a kind-2 round dated today (probe 104: all 11 offers). Offer_Check's refusal (2) fails closed (first_unsupported).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/user_tracker.h"
#include "scout/club_pass.h"

namespace pes::ml {

struct IncomingReport {
  bool posted = false;          // false: invalid input, nothing changed (issues say why)
  uint16_t team = kNoContract;  // the TeamContract's station id (its list-1 slot is the last one)
  uint16_t player = kNoContract;  // the PlayerContract's station id (a transfer; registered, in no tracker list)
  uint32_t due = kDateInvalid;  // the round's date B
  std::vector<std::string> issues;
};

// ComAgent_FlushDeals' post of one CPU deal whose seller is the manager's club, on `today` (w.date is not read). The deal's fee, loan end,
// contract end, wage and offer value are taken as given. Invalid (nothing changes) unless the seller is the manager's club, the buyer
// another club and the player a held record in the user squad. `rng` null: the PlayerContract's answer is queued for the day's
// SendDueNegotiations instead (reported; deliver_negotiation).
IncomingReport post_incoming_offer(World& w, const MlTables& t, const scout::PassDeal& deal, uint32_t today,
                                   pes::competition::Xorshift128* rng, DealsReport* r);

}  // namespace pes::ml
