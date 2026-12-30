#include "ml/player_actions.h"

#include <algorithm>

#include "ml/messages.h"
#include "ml/negotiation_view.h"
#include "ml/user_precheck.h"
#include "ml/user_renewal.h"
#include "ml/user_tracker.h"

namespace pes::ml::view {
namespace {

using A = PlayerAction;

const Contract* loan_contract(const World& w, const std::vector<ContractRef>& loans, uint32_t player) {
  for (const ContractRef& r : loans)
    if (const Contract* c = live(w.deals.station, r); c && c->player == player) return c;
  return nullptr;
}

// How the talks stand; talks that ended have left their slot, so to the menu they are none.
TalksState state(const World& w, size_t list, uint32_t player) {
  const TalksState s = talks_state(w, list, player);
  return s == TalksState::ended ? TalksState::none : s;
}
bool answered(TalksState s) { return s == TalksState::accepted || s == TalksState::offered_again; }   // the other side's word stands

std::vector<A> renewal(const World& w, uint32_t player) {   // 0x140B52770
  const auto e = w.deals.entry_state.find(player);
  const uint8_t entry = e == w.deals.entry_state.end() ? 0 : e->second;
  if (state(w, 1, player) == TalksState::agreed || tracker_holds_player(w, player, 0, true) || entry == kEntryNoRenewal) return {};
  const TalksState s = state(w, 2, player);
  if (s == TalksState::none) return entry == kEntryRefused ? std::vector<A>{A::refuse_renewal, A::renew} : std::vector<A>{A::renew};
  if (s == TalksState::sent) return {entry == kEntryRefused ? A::refuse_renewal : A::end_renewal};
  if (s == TalksState::sent_again) return {A::keep_renewal_offer, A::end_renewal};
  if (answered(s)) return {A::accept_renewal, A::renegotiate_renewal, entry == kEntryRequested ? A::refuse_renewal : A::end_renewal};
  return {};
}

}  // namespace

std::vector<uint32_t> negotiation_players(const World& w, NegotiationList list) {
  std::vector<uint32_t> out;
  if (list == NegotiationList::youth) return youth_players(w);
  if (list == NegotiationList::my_team) {
    const Team* club = w.user_team();
    if (!club) return out;
    for (size_t i = 0; i < std::min(club->roster.size(), club->slots.size()); ++i)
      if (club->slots[i] < club->roster.size() && !on_loan(w.players[club->roster[club->slots[i]]])) out.push_back(club->roster[club->slots[i]]);
    for (const LentView& l : lent_view(w)) out.push_back(l.player);
    return out;
  }
  for (const TrackerSlot& slot : w.deals.lists[0]) {
    const auto player = slot_subject(w.deals.station, slot);
    const Contract* last = slot_round_contract(w.deals.station, slot, kContractAnyKind, 0);
    if (player && !(last && (last->status == 4 || last->status == 5) && !date_before(w.date, last->status_date))) out.push_back(*player);
  }
  for (const ContractRef& r : w.deals.loaned_in) if (const Contract* c = live(w.deals.station, r)) out.push_back(c->player);
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

std::optional<size_t> talks_slot(const World& w, size_t list, uint32_t player) {
  const auto& slots = w.deals.lists[list];
  const auto at = std::find_if(slots.begin(), slots.end(), [&](const TrackerSlot& s) { return slot_subject(w.deals.station, s) == player; });
  return at == slots.end() ? std::nullopt : std::optional<size_t>(size_t(at - slots.begin()));
}

std::optional<PlayerActions> player_actions(const World& w, const MlTables& t, NegotiationList list, uint32_t player) {
  const Player& p = w.players.at(player);
  PlayerActions out;
  const auto offer_slot = talks_slot(w, 1, player);
  const Contract* offer = offer_slot ? slot_round_contract(w.deals.station, w.deals.lists[1][*offer_slot], kContractTeam, 0) : nullptr;
  const std::optional<bool> at_cap = pays_fee_cap(w, t, offer);
  if (!at_cap) return std::nullopt;
  const auto entry = w.deals.entry_state.find(player);
  // For nothing, once the club lets his contract run out (0x140EE8770).
  const bool for_nothing = offer && offer->fee_first <= 0 && offer->members.empty() && entry != w.deals.entry_state.end() && (entry->second == kEntryRefused || entry->second == kEntryNoRenewal);
  const bool leaves = (*at_cap && offer && offer->status != 2) || for_nothing;   // 0x140EE8C20

  const TalksState sale = state(w, 1, player), purchase = state(w, 0, player);
  const bool bid = answered(sale) || sale == TalksState::offered;
  const std::vector<A> answers{A::accept, A::renegotiate, A::end_talks};
  switch (list) {
    case NegotiationList::my_team: {   // 0x140B52380
      if (!leaves) out.renewal = renewal(w, player);
      if (bid) out.transfer = *at_cap || for_nothing ? std::vector<A>{A::accept} : answers;
      else if (sale == TalksState::sent_again) out.transfer = {A::keep_offer};
      if (const Contract* c = loan_contract(w, w.deals.loaned_out, player); c && c->buyout && c->buyout->byte_10) out.transfer.push_back(A::receive_fee);
      break;
    }
    case NegotiationList::other_teams:   // 0x140B52990
      if (purchase == TalksState::sent) out.transfer = {A::end_talks};
      else if (purchase == TalksState::sent_again) out.transfer = {A::keep_offer, A::end_talks};
      else if (answered(purchase)) out.transfer = w.deadline_started && !w.deadline_hours ? std::vector<A>{A::accept, A::end_talks} : answers;
      else if (const Contract* c = loan_contract(w, w.deals.loaned_in, player); c && !talks_slot(w, 0, player) && on_loan(p)) {
        if (!c->buyout) out.transfer = {A::start_talks};
        else if (!c->buyout->byte_10) out.transfer = {A::exercise_option};
      }
      break;
    case NegotiationList::youth:   // 0x140B52DA0
      if (purchase == TalksState::agreed) break;
      if (bid) out.transfer = answers;
      else if (sale == TalksState::sent_again) out.transfer = {A::keep_offer};
      out.transfer.push_back(A::sign_youth);
      break;
  }

  out.management = {watched(p) ? A::unlist : A::list};   // 0x140B51ED0
  if (w.dev.at(player).phase) out.management.push_back(A::team_role);
  if (list == NegotiationList::my_team && sale != TalksState::agreed && !on_loan(p)) {
    if (!ends_career(p)) out.management.push_back(A::transfer_policy);
    const std::optional<bool> window = first_window_open(w, w.date);
    if (!window) return std::nullopt;
    if (*window && !leaves) out.management.push_back(A::release);
  }
  if (list == NegotiationList::youth) out.management.push_back(loan_listed(p) ? A::unloan_list : A::loan_list);
  return out;
}

std::vector<uint32_t> listed_players(const World& w) {
  std::vector<uint32_t> out;
  for (uint32_t p = 0; p < w.players.size(); ++p) if (w.players[p].id30 && watched(w.players[p])) out.push_back(p);
  return out;
}

std::vector<A> list_actions(const World& w, PlayerListKind kind, uint32_t player) {
  const Player& p = w.players.at(player);
  const bool role = w.dev.at(player).phase != 0;
  std::vector<A> out;
  const A mark = watched(p) ? A::unlist : A::list;
  if (kind == PlayerListKind::squad) {
    out = {mark, A::nickname};
  } else {
    // The original reads his state and bits 4 and 5 (he has just moved or is about to); a borrowed player has no entry about talks. State 6 has entries of its
    // own that we have not read, and no player of a career had it: none here.
    const uint32_t state = state_of(p);
    const bool moving = moves_now(p);
    if (!on_loan(p) && state != 4 && state != 6) {
      const bool ours = p.team0 == w.manager_club && p.team0 != kNoTeam, youth = in_youth_pool(p);
      if (youth && kind == PlayerListKind::scouted && !moving) out = {A::sign_youth};
      else if ((state == 1 || state == 2) && !moving) out = {A::start_talks};
      else if (!ours && !youth && !moving) out = {A::start_talks, A::borrow_year, A::borrow_half};
      if (not_offered(w, kCmdOfferTransfer, player, {})) out.clear();
    }
    if (state != 4 && state != 6) out.push_back(mark);
  }
  if (role) out.push_back(A::team_role);
  out.push_back(A::compare);
  out.push_back(A::end_comparison);
  return out;
}

std::optional<UserCommand> action_command(const World& w, PlayerAction action, NegotiationList list, uint32_t player) {
  UserCommand c;
  if (action == A::exercise_option) {
    const Contract* loan = loan_contract(w, w.deals.loaned_in, player);
    if (!loan) return std::nullopt;
    c.id = kCmdExerciseBuyOut;
    c.contract_a = loan->id;
    return c;
  }
  if (action == A::sign_youth || action == A::release) {
    c.id = action == A::release ? kCmdRelease : kCmdSignYouth;
    c.player = player;
    return c;
  }
  if (action == A::renew || action == A::start_talks || action == A::borrow_year || action == A::borrow_half) {   // 0x140CC45D0: a borrowed player is bought from the club that lent him
    const Player& p = w.players.at(player);
    c.id = action == A::renew ? kCmdRenewalOffer : action == A::borrow_year ? kCmdOfferLoan : action == A::borrow_half ? kCmdOfferShortLoan : kCmdOfferTransfer;
    c.player = player;
    c.player_id = p.id30;
    c.buyer = w.manager_club;
    c.seller = on_loan(p) ? p.loan_owner : p.team0;
    return c;
  }
  if (action != A::accept && action != A::accept_renewal) return std::nullopt;
  const TalkKind kind = action == A::accept_renewal ? TalkKind::Renewal : list == NegotiationList::other_teams ? TalkKind::Purchase : TalkKind::Sale;
  for (const TalkView& t : talks(w, kind)) {
    if (t.player != player || t.terms.empty()) continue;
    c.id = kind == TalkKind::Purchase ? kCmdAcceptPurchase : kind == TalkKind::Sale ? kCmdAcceptOffer : kCmdAcceptRenewal;
    c.contract_a = t.terms[0].contract;
    c.contract_b = t.terms.size() > 1 ? t.terms[1].contract : kNoContract;
    c.slot = uint32_t(t.slot);
    return c;
  }
  return std::nullopt;
}

}  // namespace pes::ml::view
