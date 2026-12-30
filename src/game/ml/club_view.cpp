#include "ml/club_view.h"

#include <algorithm>

#include "ml/date.h"
#include "ml/messages.h"
#include "ml/player_search.h"
#include "ml/regulation_queries.h"
#include "ml/user_renewal.h"
#include "ml/user_tracker.h"

namespace pes::ml::view {
namespace {

bool holds(const Team& t, uint32_t player) { return std::find(t.roster.begin(), t.roster.end(), player) != t.roster.end(); }

// Signed for good this season, since the manager took over.
bool new_here(const World& w, const MlTables& t, uint32_t club, const Player& p) {
  return date_before(p.joined, club_season(w, t.competitions, club).last) && date_before(w.season_start, p.joined) && date_before(w.job.since(), p.joined);
}
bool not_renewed(const World& w, uint32_t player) {
  const auto entry = w.deals.entry_state.find(player);
  return entry != w.deals.entry_state.end() && entry->second == kEntryNoRenewal;
}

Movement movement(const World& w, const MlTables& t, const Team& club, uint32_t player) {
  using enum Movement::Kind;
  const Player& p = w.players[player];
  const bool queued = queued_deal_of(w.deals, player) != nullptr;
  if (!holds(club, player)) {
    if (in_youth_pool(p)) {
      if (negotiation_agreed(w, 1, player)) return {player, lent, p.team0};
      return {player, negotiation_agreed(w, 0, player) ? joined : none};
    }
    if (on_loan(p) && p.loan_owner == club.handle) return {player, queued ? joined : lent, p.team0};
    return {player, joined};
  }
  if (queued || not_renewed(w, player)) return {player, released};
  if (ends_career(p)) return {player, retires};
  if (on_loan(p)) return {player, borrowed, p.loan_owner};
  return {player, new_here(w, t, club.handle, p) ? joined : none};
}

}  // namespace

std::vector<CalledUp> called_up(const World& w) {
  std::vector<CalledUp> out;
  if (const Team* club = w.user_team())
    for (const uint32_t p : club->roster)
      if (const auto nation = std::ranges::find_if(w.teams, [&](const Team& t) { return t.national && holds(t, p); }); nation != w.teams.end()) out.push_back({p, nation->handle});
  return out;
}

std::vector<uint32_t> absent_players(const World& w) {
  std::vector<uint32_t> out;
  if (const Team* club = w.user_team()) std::ranges::copy_if(club->roster, std::back_inserter(out), [&](uint32_t p) { return w.players[p].days_out > 0; });
  return out;
}

std::vector<Movement> movements(const World& w, const MlTables& t) {
  std::vector<Movement> out;
  const Team* club = w.user_team();
  if (!club) return out;
  for (const uint32_t p : club->roster)
    if (not_renewed(w, p) || ends_career(w.players[p]) || new_here(w, t, club->handle, w.players[p])) out.push_back(movement(w, t, *club, p));
  for (const auto* list : {&w.deals.loaned_out, &w.deals.loaned_in})
    for (const ContractRef& ref : *list)
      if (const Contract* c = live(w.deals.station, ref)) out.push_back(movement(w, t, *club, contract_player(*c)));
  for (const auto& deal : w.deals.queued) {
    const Contract* c = deal.empty() ? nullptr : find_contract(w.deals.station, deal.back());
    if (c && c->status == 4 && !in_youth_pool(w.players[contract_player(*c)])) out.push_back(movement(w, t, *club, contract_player(*c)));
  }
  return out;
}

std::vector<PlayerResults> player_results(const World& w, const MlTables& t) {
  constexpr size_t kMost = 40;
  constexpr int kFriendly = 103, kExhibition = 58;   // regulations that do not count
  std::vector<PlayerResults> out;
  const Team* club = w.user_team();
  if (!club) return out;
  PlayerResults empty, all;
  for (const uint32_t p : listed_squad(w, club->handle)) if (empty.rows.size() < kMost) empty.rows.push_back({p});
  all = empty;
  std::vector<ListedCompetition> order;
  std::vector<PlayerResults> by_competition;
  const Season season = club_season(w, t.competitions, club->handle);
  for (const Match& m : w.matches) {
    if ((m.home != club->handle && m.away != club->handle) || date_before(m.date, season.first) || date_before(season.last, m.date) || m.reg == kFriendly || m.reg == kExhibition) continue;
    std::vector<PlayerResults*> tables{&all};
    const auto places = counted_in(w, m.reg);
    for (const auto& c : places)
      if (std::find(order.begin(), order.end(), c) == order.end()) order.push_back(c), by_competition.push_back(empty), by_competition.back().competition = c;
    for (const auto& c : places) tables.push_back(&by_competition[size_t(std::find(order.begin(), order.end(), c) - order.begin())]);
    for (const Match::ResultEntry& e : m.result[m.home == club->handle ? 0 : 1])
      for (PlayerResults* table : tables)
        for (PlayerResults::Row& r : table->rows) {
          if (e.ref >> 32 == 0 || e.ref != (uint64_t(r.player) | uint64_t(w.players[r.player].id30) << 32)) continue;
          r.matches += e.played;
          r.goals += e.goals;
          r.assists += e.assists;
          r.rated += e.rating != 0;
          r.ratings += e.rating;
        }
  }
  sort_competitions(w, order);
  if (by_competition.size() != 1) out.push_back(std::move(all));
  for (const auto& c : order) out.push_back(*std::ranges::find_if(by_competition, [&](const PlayerResults& r) { return r.competition == c; }));
  return out;
}

}  // namespace pes::ml::view
