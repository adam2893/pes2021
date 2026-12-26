#include "ml/player_event_career.h"

#include <algorithm>

#include "ml/awards.h"
#include "ml/date.h"
#include "ml/messages.h"
#include "ml/regulation_queries.h"
#include "ml/squad.h"
#include "ml/user_renewal.h"
#include "scout/player_search.h"

namespace pes::ml {
namespace {

uint32_t day_before(uint32_t d) { return date_from_day_number(day_number(d) - 1); }

int policy_of(const World& w, uint32_t player) {
  const auto it = w.deals.offer_policy.find(player);
  return it == w.deals.offer_policy.end() ? 0 : it->second;
}

}  // namespace

CareerEventConditions::CareerEventConditions(const World& w, const MlTables& t, uint32_t date)
    : w_(w), lists_(build_manager_lists(manager_input(w, t.development.rating))), window_(scout::transfer_window_date(date)), contract_bound_(kDateInvalid) {
  const int league = first_league_regulation(w, w.manager_club);
  league_complete_ = regulation_complete(w, league);
  relegated_ = league_complete_ && in_relegation_zone(w, t.competitions, league, w.manager_club);
  if (const auto a = w.awards.find(league); a != w.awards.end())  // 0x140F63B40
    for (const World::Award& e : a->second)
      if (e.kind >= award::kFirstOfEleven && e.kind <= award::kLastOfEleven) eleven_.insert(e.player);
  // 0x140F65B60. Without the window events (a World a test made) every contract runs on.
  if (const auto end = next_contract_window_end(w, day_before(date)))
    if (const auto start = next_window_start(w, *end)) contract_bound_ = day_before(*start);
}

bool CareerEventConditions::contract_runs_on(uint32_t player) const {
  const Player& p = w_.players[player];
  if (p.contract_year == 0 || is_invalid_date(contract_bound_)) return true;
  return !date_before(make_date(p.contract_year, p.contract_month, month_length(p.contract_month)), contract_bound_);
}

// 0x140F5F9A0: his club is the one in record +0x160, or a club of leagues 19 and 80 with its reserve side there while +0x160 is such a reserve side.
bool CareerEventConditions::at_the_club_he_came_from(uint32_t player) const {
  const Player& p = w_.players[player];
  if (p.team0 == p.loan_owner) return true;
  const auto plays_there = [&](uint32_t team) { return league_regulation_19_or_80(w_, team); };
  const Team* from = w_.team_of(p.loan_owner);
  return from && from->parent != kNoTeamSlot && plays_there(p.loan_owner) && plays_there(from->parent) && plays_there(p.team0) &&
         std::any_of(w_.teams.begin(), w_.teams.end(), [&](const Team& s) { return s.parent == p.team0 && plays_there(s.handle); });
}

bool CareerEventConditions::member(int type, uint32_t player) const {
  switch (type) {
    case 1: case 2: case 5: return policy_of(w_, player) == kOffersAboveValue;  // 0x140F65D90
    case 4: return contract_runs_on(player);
    case 6: return eleven_.count(player) != 0;
    case 10: {
      const auto st = w_.deals.entry_state.find(player);
      return st != w_.deals.entry_state.end() && st->second == kEntryRefused;
    }
    case 14: return league_complete_ && eleven_.count(player) != 0;
    case 17: {
      const auto& best = lists_.top_rated;
      const auto end = best.begin() + std::ptrdiff_t(std::min<size_t>(7, best.size()));
      return relegated_ && std::find(best.begin(), end, player) != end;
    }
    case 20: return window_ && contract_runs_on(player) && at_the_club_he_came_from(player);
    default: return lists_.member(type, player);
  }
}

int event_tracker_gate(const World& w, uint32_t player) {
  if (const auto st = w.deals.entry_state.find(player); st != w.deals.entry_state.end() && st->second == kEntryNoRenewal) return 1;
  return policy_of(w, player) == kRefuseOffers ? 2 : 0;
}

bool in_exchange_talks(const World& w, uint32_t player) {
  const Team* u = w.user_team();
  const bool own = u && std::find(u->roster.begin(), u->roster.end(), player) != u->roster.end();
  for (const TrackerSlot& slot : w.deals.lists[own ? 0 : 1])
    for (size_t back : {0u, 1u})
      if (const Contract* c = slot_round_contract(w.deals.station, slot, kContractTeam, back); c && team_contract_includes(*c, player)) return true;
  return false;
}

bool offer_talks_over(const World& w, uint32_t player) {
  return !negotiation_alive(w, 1, player) &&
         std::none_of(w.agents.deal_queue.begin(), w.agents.deal_queue.end(), [&](const PassDeal& d) { return d.player == player; });
}

}  // namespace pes::ml
