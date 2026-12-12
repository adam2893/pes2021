// One CPU deal as the agents plan and queue it (ComAgent_PlanTransfer's offers, the player-event generator's offer): the agent deal queue's
// unit (World::agents.deal_queue, ml/agent_queue.h). Moved from scout/club_pass.h (session 123, A7 I2b) so the World can hold the queue;
// scout::PassDeal stays an alias.
#pragma once
#include <cstdint>

namespace pes::ml {

struct PassDeal {
  uint32_t player = 0;                  // player index
  uint32_t buyer = 0xFFFFFFFFu, seller = 0xFFFFFFFFu;
  bool loan = false;                    // a transfer offer with a loan end and no contract (move record kind 1)
  uint32_t loan_end = 0x0000FFFFu;
  uint32_t contract_end = 0x0000FFFFu;  // the contract offer's end (none on a loan)
  int32_t wage = 0;
  int32_t offer_value = 0;              // the contract offer's value (Finance_Player_OfferValue at the offer; none on a loan)
  int32_t fee = 0;
  int plan_kind = 1;                   // the queue entry's +0x18 (agent +0xAE8 during the flush): the PlanTransfer kind (club pass 1; layer
                                       // sets: 2 for set 1, 1 for set 2, 0 for 3 and 4), or the player event row's offer flag (I2b)
  bool transfer = false;                // a transfer offer was made (the player's state not 2 or 4); with !loan also a contract offer
  bool operator==(const PassDeal&) const = default;
};

}  // namespace pes::ml
