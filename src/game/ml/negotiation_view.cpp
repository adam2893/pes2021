#include "ml/negotiation_view.h"

#include <algorithm>

#include "ml/messages.h"
#include "ml/regulation_queries.h"
#include "ml/user_tracker.h"

namespace pes::ml::view {

std::optional<HeldTerms> held_terms(const World& w, uint32_t player) {
  const Contract* c = find_entry(w.deals, player);
  if (!c) return std::nullopt;
  HeldTerms t{day_of(c->end), c->offer_value, {}};
  std::copy(c->options.begin(), c->options.end(), t.bonuses.begin());
  return t;
}

TransferPolicy transfer_policy(const World& w, uint32_t player) {
  const auto p = w.deals.offer_policy.find(player);
  const uint8_t offers = p == w.deals.offer_policy.end() ? 0 : p->second;
  return {transfer_listed(w.players[player]), loan_listed(w.players[player]), (offers & kOffersAboveValue) != 0, (offers & kRefuseOffers) != 0};
}

RenewalPlan renewal_plan(const World& w, uint32_t player) {
  const auto s = w.deals.entry_state.find(player);
  return s == w.deals.entry_state.end() ? RenewalPlan::open : s->second == 2 ? RenewalPlan::on_hold : s->second == 3 ? RenewalPlan::none : RenewalPlan::open;
}

SeasonFigures season_figures(const World& w, const MlTables& t, uint32_t player) {
  SeasonFigures f;
  int graded = 0, sum = 0;
  const Season season = club_season(w, t.competitions, w.manager_club);
  for (const Match& m : w.matches) {
    if ((m.home != w.manager_club && m.away != w.manager_club) || !has_date(m.date) || date_before(m.date, season.first) || date_before(season.last, m.date) || m.reg == 58 || m.reg == 103) continue;
    for (const Match::ResultEntry& e : m.result[m.home == w.manager_club ? 0 : 1]) {
      if (!e.played || uint32_t(e.ref) != player) continue;
      ++f.matches;
      f.goals += e.goals;
      f.assists += e.assists;
      if (e.rating) ++graded, sum += e.rating;
    }
  }
  if (graded) f.grade = sum / 10.0 / graded;
  return f;
}

std::vector<uint32_t> clubs_in_contact(const World& w, uint32_t player) {
  std::vector<uint32_t> out;
  for (const PendingEvent& e : w.player_events.pending) {
    if (e.player != player) continue;
    const bool over = has_date(e.date) && day_number(w.date) > day_number(e.date) + e.param;
    for (size_t i = over ? 1 : 0; i < e.clubs.size(); ++i) if (e.clubs[i] != kNoTeam) out.push_back(e.clubs[i]);
    break;
  }
  return out;
}

std::vector<uint32_t> youth_players(const World& w) {
  std::vector<uint32_t> out;
  for (uint32_t p = 0; p < w.players.size(); ++p) if (w.dev[p].present && in_youth_pool(w.players[p]) && w.players[p].team0 == w.manager_club) out.push_back(p);
  return out;
}

std::vector<uint32_t> players_in_talks(const World& w, TalkKind kind) {
  std::vector<uint32_t> out;
  for (const TalkView& t : talks(w, kind)) if (t.player && std::find(out.begin(), out.end(), *t.player) == out.end()) out.push_back(*t.player);
  return out;
}

}  // namespace pes::ml::view
