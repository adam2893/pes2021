#include "ml/user_incoming.h"

#include <optional>

#include "ml/date.h"
#include "ml/user_answer.h"
#include "ml/user_offer.h"
#include "ml/messages.h"
#include "ml/user_precheck.h"

namespace pes::ml {
namespace {

// UserClub_TrackerAddNegotiation's list-1 branch (0x140F093E0): the offer, then what it means for the club.
void post_incoming_offer(World& w, const MlTables& t, const Contract& tc, std::vector<std::string>& issues) {
  const auto post = [&](World::Message m) {
    m.a = player_message(w, 0, tc.player).a;
    m.team = tc.buyer;
    post_message(w, m);
  };
  post(new_message(msg::kIncomingOffer));
  const std::optional<bool> cap = pays_fee_cap(w, t, &tc);
  if (!cap) issues.push_back("incoming offer: the fee cap is not decidable; message 0x52 not posted");
  else if (*cap) post(amount_message(msg::kFeeCapOffer, tc.fee_first));
  // sub_140EE8770: no fee, no exchange player, and the player's tracker state 2 or 3.
  const auto st = w.deals.entry_state.find(tc.player);
  if (tc.fee_first <= 0 && tc.members.empty() && st != w.deals.entry_state.end() && (st->second == 2 || st->second == 3))
    post(amount_message(msg::kFreeAgreement, tc.fee_first));
}

}  // namespace

IncomingReport post_incoming_offer(World& w, const MlTables& t, const scout::PassDeal& deal, uint32_t today,
                                   pes::competition::Xorshift128* rng, DealsReport* r) {
  IncomingReport rep;
  const uint32_t user = w.manager_club;
  if (user == 0xFFFFFFFFu || deal.seller != user || deal.buyer == user || !w.team_of(deal.buyer)) {
    rep.issues.push_back("incoming offer: the seller must be the manager's club and the buyer another held club");
    return rep;
  }
  if (deal.player >= w.players.size() ||
      (w.players[deal.player].team0 != user && (w.players[deal.player].w13c & 0xF) != 3)) {  // PlayerEvent_DailyStep_ML's player filter
    rep.issues.push_back("incoming offer: the player is not a held record of the user club");
    return rep;
  }
  // ComAgent_RoundDeadline for the TeamContract's kind-1 round, the user club as seller: the window end (probe 101's 11 offers). The
  // PlayerContract's kind-1 round is due today (RoundUsesWindowEnd: no PlayerContract test in game kind 9; probe 104).
  const std::optional<uint32_t> due = answer_round_deadline(w, today);
  if (!due) {
    rep.issues.push_back("incoming offer: calendar events 5 / 8 missing, the round date is not computable");
    return rep;
  }
  if (w.deals.station.contracts.size() + 2 > size_t(kNoContract)) {
    rep.issues.push_back("incoming offer: the station's u16 ids are exhausted");
    return rep;
  }
  // The TeamContract (sub_140F2A2B0): payload +0 the seller, +4 the player, +0xC and +0x10 the fee, +0x14 the loan date; status 1.
  Contract tc;
  tc.kind = kContractTeam;
  tc.buyer = deal.buyer;
  tc.subject = deal.seller;
  tc.player = deal.player;
  tc.fee = tc.fee_first = deal.fee;
  tc.loan_date = deal.loan ? deal.loan_end : kDateInvalid;
  rep.team = register_contract(w.deals.station, tc, 1);
  // The PlayerContract of a transfer (ComAgent_BuildContractOffer): registered with status 1 after the TeamContract (sub_140EEF1C0).
  if (!deal.loan) {
    Contract pc;
    pc.kind = kContractPlayer;
    pc.buyer = deal.buyer;
    pc.subject = deal.player;
    pc.end = deal.contract_end;
    pc.wage = deal.wage;
    pc.offer_value = deal.offer_value;
    rep.player = register_contract(w.deals.station, pc, 1);
  }
  rep.due = *due;
  rep.posted = true;
  // ComAgent_FlushDeals: one post per queued contract, in queue order (TeamContract first). ComAgent_PostDealMessage pushes each onto the
  // agent's list 4 (A7 I3; group = the TeamContract's, which the PlayerContract joins) before the post reaches the receiver -> list 1.
  const Contract* team = find_contract(w.deals.station, rep.team);
  const ContractRef group = team ? reference(*team) : ContractRef{};
  for (uint16_t id : {rep.team, rep.player}) {
    if (id == kNoContract) continue;
    const bool pc = id == rep.player;
    const Negotiation n{{Round{id, 1, today, pc ? today : *due}}};
    agent_post(w.deals, n, group, user);
    if (r) r->station_messages.push_back({kMsgOfferRound, id});
    if (add_negotiation(w.deals, 1, n, r) == AddResult::Appended)  // the PlayerContract: dropped (NoSlot)
      post_incoming_offer(w, t, *team, rep.issues);
    // A7 I3b: the agent's ComAgent_OnRoundKind1. The TeamContract (due at the window end) is not queued: probe 101 found all 11 still
    // unanswered on 1/9 (the reason is not read). The PlayerContract, due today, is answered at once (SendNegotiation -> AnswerOffer).
    if (pc) deliver_negotiation(w, t, n, today, rng, r, &rep.issues);
  }
  return rep;
}

}  // namespace pes::ml
