// The CPU agent's deal queue and its flush (A7 I2b, docs/a7-path-i-criteria-2026-12-12.md 8.1; notes "Session 123"). One implementation
// of offer delivery for every producer: the player-event generator (PlayerEvent_DailyStep_ML), the agents' club and layer passes
// (ComAgent_DailyWork, T7) and the flush at the end of the agents' block (ComAgent_DailyClubPass -> ComAgent_FlushDeals 0x140F30BF0).
//
// FlushDeals posts every queued entry in queue order and then clears the queue, so an entry is posted once however many callers flush
// on a day. A deal whose seller is the manager's club reaches the user club's receiver (`post_incoming_offer`, I1); a CPU-to-CPU deal
// goes through the agents' negotiation chain, which the port models as T7's behavioural execution (`scout::flush_deals`).
// fidelity: behavioural (static, probable). The PlayerSearch sale object (FlushDeals posts only while it exists) is taken as alive.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/user_tracker.h"

namespace pes::ml {

// sub_140F344C0: push_back onto the agent's queue (+0x250).
void queue_deal(World& w, const PassDeal& d);

struct FlushReport {
  size_t posted_incoming = 0;        // deals posted to the user club (list 1)
  std::vector<PassDeal> executed;    // CPU deals executed, in queue order
  size_t refused = 0;                // CPU deals the flush's re-check refused
  std::vector<std::string> issues;
};

// ComAgent_FlushDeals on `today`: every queued deal in order, then the queue is empty. Nothing happens on an empty queue.
// `rng`: the day's generator (an incoming offer's PlayerContract is answered with one Below(100), A7 I3b); null queues that answer.
FlushReport flush_agent_deals(World& w, const MlTables& t, uint32_t today, pes::competition::Xorshift128* rng, DealsReport* r);

}  // namespace pes::ml
