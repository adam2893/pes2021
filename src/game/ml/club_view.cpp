#include "ml/club_view.h"

#include <algorithm>
#include <iterator>

#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/messages.h"
#include "ml/player_card.h"
#include "ml/player_search.h"
#include "ml/regulation_queries.h"
#include "ml/user_renewal.h"
#include "ml/user_tracker.h"
#include "ml/user_training.h"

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

std::vector<PlayerResults> player_results(const World& w, const MlTables& t, uint32_t team) {
  constexpr size_t kMost = 40;
  constexpr int kFriendly = 103, kExhibition = 58;   // regulations that do not count
  std::vector<PlayerResults> out;
  const Team* club = w.team_of(team);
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

namespace {

// 0x14153AA60: a role of a higher rank and category than his own, for which he has the personality and all but ten of the points.
bool in_line_for(const World& w, const pes::team::DevTables& t, uint32_t player, int phase) {
  constexpr size_t kRank = 0x28;
  constexpr int kProtege = 2, kYouthProspect = 1, kClose = 10;
  const pes::team::DevSamplePlayer& d = w.dev[player];
  if (d.phase == phase || d.phase < 0 || size_t(d.phase) >= t.phase_rows.size() || t.phase_rows[size_t(d.phase)][kRank] <= t.phase_rows[size_t(phase)][kRank] ||
      phase_category(t, d.phase) >= phase_category(t, phase) || phase == kProtege) return false;
  if (const World::TrainingEntry* e = find_training_entry(w, player); phase == kYouthProspect && !(e && e->from_youth)) return false;
  const int age = w.players[player].age;                // 0x14153A3C0
  if ((phase == 20 && age > 21) || (phase == 21 && age > 23)) return false;
  if (!phase_check({d.phase, d.pairs, uint8_t(d.progress)}, t, phase)[0]) return false;
  static constexpr std::array<int, 8> kPoints{255, 0, 64, 64, 160, 160, 255, 255};   // by category
  return int(uint8_t(d.progress)) >= kPoints[size_t(phase_category(t, phase))] - kClose;
}

}  // namespace

TeamRole team_role(const World& w, const MlTables& t, int phase) {
  TeamRole out;
  const Team* club = w.user_team();
  const pes::team::DevTables& dev = t.development.dev;
  if (phase <= 0 || size_t(phase) >= dev.phase_rows.size() || !club) return out;
  static constexpr std::array<int, 8> kStars{3, 1, 3, 2, 3, 3, 4, 5};   // 0x140B760E0, by category
  constexpr int kEither = 8;
  out.stars = kStars[size_t(phase_category(dev, phase))];
  out.strengths = role_strengths(phase);
  for (int scale = 0; scale < 4; ++scale)               // 0x14153E0B0
    for (size_t side = 0; side < 2; ++side)
      for (int j = 0; j < 4; ++j) {
        const int wanted = phase_pair_category(dev, phase, j);
        if (wanted == dev.pairs[size_t(scale) * 2 + side] || (wanted == kEither && phase_category(dev, phase) == 2 && j == scale)) out.personality[size_t(scale)][side] = true;
      }
  std::vector<uint32_t> best = club->roster;            // 0x140B74840
  std::ranges::sort(best);
  std::ranges::stable_sort(best, std::ranges::greater{}, [&](uint32_t p) { return player_view(w, t.development, p).rating; });
  for (const uint32_t p : best) {
    if (w.dev[p].phase == phase) out.holders.push_back({p, phase == 18 || phase == 19 ? 0 : w.dev[p].bucket});
    if (in_line_for(w, dev, p, phase)) out.candidates.push_back(p);
  }
  return out;
}

}  // namespace pes::ml::view
