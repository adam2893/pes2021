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
//   4. The CPU agent does not answer its own offer (probe 101: all 11 still status 1 with one round on 1/9, before the tracker step closed
//      them), so nothing is queued on the port's agent lists and nothing is drawn. The slot lapses through the tracker step (flag D).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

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
// another club and the player a held record in the user squad.
IncomingReport post_incoming_offer(World& w, const scout::PassDeal& deal, uint32_t today, DealsReport* r);

}  // namespace pes::ml
