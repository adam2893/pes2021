#include "ml/random_selection.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <numeric>
#include <set>

#include "match/match_day.h"
#include "ml/career_formations.h"
#include "ml/career_view.h"
#include "ml/player_search.h"
#include "team/rating.h"

namespace pes::ml {
namespace {

constexpr int kGoalkeeper = 0, kLeftBack = 2, kRightBack = 3, kPositions = 13, kAble = 2, kNotAffected = 2;
constexpr int kStars = 10;                                   // the first of each side is one of its ten best
constexpr std::array<int, 9> kQuota{2, 3, 2, 2, 3, 2, 2, 3, 2};   // 0x142989A30, per group (group_of)
constexpr std::array<int, kPositions> kEnough{2, 4, 2, 2, 3, 3, 2, 2, 3, 2, 2, 2, 2};   // 0x1429899E8, the squad's summed ability per position
constexpr float kDrawMean = 0.15f, kDrawSpread = 0.36f, kTradeSpread = 0.04f;

bool better(const Drawable& a, const Drawable& b) { return a.rating != b.rating ? a.rating > b.rating : a.id < b.id; }   // 0x141564A80

Drawable drawable(const World& w, const DevelopmentTables& t, uint32_t player) {
  Drawable d{.player = player, .id = w.players[player].id30, .position = w.dev[player].f[0]};
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(w.dev[player].f.begin(), g.size(), g.begin());
  d.rating = pes::team::player_rating(g, t.rating);
  for (int p = 0; p < kPositions; ++p) d.ability[size_t(p)] = uint8_t(pes::team::position_flag(g, p));
  return d;
}

// 0x141562CA0: goalkeepers, centre backs, left backs, right backs, central and defensive midfielders, the left and the right wing, those behind the
// forwards, centre forwards. A wide midfielder who can play full back counts as a left back, the right one too: as the original does.
size_t group_of(const Drawable& d) {
  constexpr std::array<size_t, kPositions> kGroup{0, 1, 2, 3, 4, 4, 5, 6, 7, 5, 6, 7, 8};
  constexpr int kLeftMidfielder = 6, kRightMidfielder = 7;
  const bool full_back = (d.position == kLeftMidfielder && d.ability[kLeftBack] >= kAble) || (d.position == kRightMidfielder && d.ability[kRightBack] >= kAble);
  return full_back ? 2 : kGroup[size_t(std::clamp(d.position, 0, kPositions - 1))];
}

void drop(Pool& pool, uint32_t player) {
  std::erase_if(pool, [player](const Drawable& d) { return d.player == player; });
}

double normal_part(double x) { return std::erfc(-x / std::sqrt(2.0)) / 2; }
// Abramowitz and Stegun 26.2.23, as 0x141587370.
double normal_point(double part) {
  const auto upper = [](double p) {
    const double t = std::sqrt(-2 * std::log(p));
    return t - ((0.010328 * t + 0.802853) * t + 2.515517) / (((0.001308 * t + 0.189269) * t + 1.432788) * t + 1);
  };
  return part < 0.5 ? -upper(part) : upper(1 - part);
}

// The eleven the program lines up, with what each is worth in his place.
struct Eleven {
  std::array<int, 11> at{}, position{}, rating{};
  int strength = 0;
};
Eleven eleven_of(const World& w, const DevelopmentTables& t, const Team& team) {
  const auto sim = sim_team(w, team);
  Eleven e;
  e.at = pes::match::auto_lineup(sim, t.rating);
  for (size_t k = 0; k < e.at.size(); ++k) {
    e.position[k] = sim.pos[k];
    e.rating[k] = e.at[k] < 0 ? 0 : pes::team::position_rating(sim.roster[size_t(e.at[k])].g, t.rating, e.position[k], kNotAffected);
    e.strength += e.rating[k];
  }
  return e;
}

}  // namespace

// 0x1415621D0 (everybody), 0x1415629E0 (teams), 0x1415628C0 (a nationality), 0x140AE4860 (the union).
Pool random_pool(const World& w, const DevelopmentTables& t, const Categories& of) {
  std::set<uint32_t> players;
  std::set<uint32_t> classic;
  for (const uint32_t team : view::classic_teams(w))
    if (const Team* record = w.team_of(team)) classic.insert(record->roster.begin(), record->roster.end());
  const auto everybody = [&](auto&& take) {   // without the classic players (the teams of list 77, the same two)
    // shortcut: whoever has a team, so a mod's players without one are left out with the youth lists; tell them apart when a mod needs it.
    for (uint32_t p = 0; p < w.players.size(); ++p)
      if (view::exists(w, p) && state_of(w.players[p]) <= 1 && !classic.contains(p)) take(p);
  };
  if (std::all_of(of.begin(), of.end(), [](const Category& c) { return c.any(); })) everybody([&](uint32_t p) { players.insert(p); });
  for (const Category& c : of) {
    for (const uint32_t team : c.teams)
      if (const Team* record = w.team_of(team)) players.insert(record->roster.begin(), record->roster.end());
    if (c.country) everybody([&](uint32_t p) { if (int(w.players[p].f144 & 0xFFFF) == *c.country) players.insert(p); });
  }
  Pool out;
  for (const uint32_t p : players) out.push_back(drawable(w, t, p));
  return out;
}

// 0x141560050, 0x14155FE20
Shortage too_few(const Pool& home, const Pool& away) {
  constexpr size_t kOutfield = 22, kKeepers = 2;
  const auto keepers = [](const Pool& p) { return size_t(std::count_if(p.begin(), p.end(), [](const Drawable& d) { return d.position == kGoalkeeper; })); };
  std::set<uint32_t> in_home;
  for (const Drawable& d : home) in_home.insert(d.player);
  Pool both;
  std::copy_if(away.begin(), away.end(), std::back_inserter(both), [&](const Drawable& d) { return in_home.contains(d.player); });
  const size_t shared_keepers = std::min(keepers(both), kKeepers), shared_outfield = std::min(both.size() - keepers(both), kOutfield);
  const auto lacks = [&](const Pool& p) {
    return p.size() < kDrawnSquad || p.size() - keepers(p) < kOutfield + shared_outfield || keepers(p) < kKeepers + shared_keepers;
  };
  return {lacks(home), lacks(away)};
}

// 0x141587180, 0x141587540
size_t normal_place(size_t n, float mean, float spread, float unit) {
  if (n <= 1) return 0;
  const double low = normal_part((0 - double(mean)) / spread), high = normal_part((1 - double(mean)) / spread);
  const double x = normal_point(low + unit * (high - low)) * spread + mean;
  return size_t(std::clamp(x, 0.0, 1.0) * double(n - 1) + 0.5);
}

// 0x141561090
std::optional<std::array<Squad, 2>> draw_squads(Pool home, Pool away, const Chance& chance) {
  if (const Shortage s = too_few(home, away); s.home || s.away) return std::nullopt;
  std::array<Pool, 2> left{std::move(home), std::move(away)};
  std::array<Pool, 2> drawn;
  for (Pool& pool : left) std::sort(pool.begin(), pool.end(), better);
  const auto take = [&](size_t side, const Drawable d) {
    drawn[side].push_back(d);
    for (Pool& pool : left) drop(pool, d.player);
  };
  const auto pick = [&](const Pool& from) { return from[normal_place(from.size(), kDrawMean, kDrawSpread, chance.unit())]; };

  const std::array<Pool, 2> best{Pool(left[0].begin(), left[0].begin() + kStars), Pool(left[1].begin(), left[1].begin() + kStars)};
  take(0, best[0][chance.below(kStars)]);
  Pool others = best[1];
  drop(others, drawn[0][0].player);
  take(1, others[chance.below(uint32_t(others.size()))]);

  for (size_t group = 0; group < kQuota.size(); ++group)
    for (int time = 0; time < kQuota[group]; ++time)
      for (size_t side = 0; side < 2; ++side) {
        const auto here = [group](const Drawable& d) { return group_of(d) == group; };
        if (std::count_if(drawn[side].begin(), drawn[side].end(), here) >= kQuota[group]) continue;
        Pool from;
        std::copy_if(left[side].begin(), left[side].end(), std::back_inserter(from), here);
        if (!from.empty()) take(side, pick(from));
      }

  for (size_t time = 0; time < kDrawnSquad; ++time)
    for (size_t side = 0; side < 2; ++side) {
      if (drawn[side].size() == kDrawnSquad || left[side].empty()) continue;
      std::optional<std::pair<int, size_t>> weakest;
      for (size_t p = 0; p < kPositions; ++p) {
        const int sum = std::accumulate(drawn[side].begin(), drawn[side].end(), 0, [p](int all, const Drawable& d) { return all + d.ability[p]; });
        if (sum < kEnough[p] && (!weakest || sum < weakest->first)) weakest = {sum, p};
      }
      const size_t place = weakest ? weakest->second : chance.below(kPositions - 1) + 1;
      Pool from;
      std::copy_if(left[side].begin(), left[side].end(), std::back_inserter(from), [place](const Drawable& d) { return size_t(d.position) == place; });
      if (from.empty()) std::copy_if(left[side].begin(), left[side].end(), std::back_inserter(from), [place](const Drawable& d) { return d.ability[place] > 0; });
      take(side, pick(from.empty() ? left[side] : from));
    }

  std::array<Squad, 2> out;
  for (size_t side = 0; side < 2; ++side) {
    if (drawn[side].size() != kDrawnSquad) return std::nullopt;
    for (const Drawable& d : drawn[side]) out[side].push_back(d.player);
  }
  return out;
}

void sort_by_rating(const World& w, const DevelopmentTables& t, Squad& squad, Equals equals) {
  Pool all;
  for (const uint32_t p : squad) all.push_back(drawable(w, t, p));
  if (equals == Equals::by_id) std::sort(all.begin(), all.end(), better);
  else std::stable_sort(all.begin(), all.end(), [](const Drawable& a, const Drawable& b) { return a.rating > b.rating; });
  std::transform(all.begin(), all.end(), squad.begin(), [](const Drawable& d) { return d.player; });
}

// 0x1415604A0, prepared by 0x141563BF0.
Trade computer_trade(const World& w, const DevelopmentTables& t, const std::array<Team, 2>& teams, size_t side, const Chance& chance) {
  const std::array<Eleven, 2> elevens{eleven_of(w, t, teams[0]), eleven_of(w, t, teams[1])};
  // What each player is worth: how much he would strengthen the other side's eleven, and how much his own would miss him.
  const auto by_worth = [&](size_t of) {
    std::vector<std::pair<int, uint32_t>> all;
    const auto sim = sim_team(w, teams[of]);
    for (size_t i = 0; i < teams[of].roster.size(); ++i) {
      int gain = 0, loss = 0;
      for (size_t k = 0; k < elevens[1 - of].at.size(); ++k)
        gain = std::max(gain, pes::team::position_rating(sim.roster[i].g, t.rating, elevens[1 - of].position[k], kNotAffected) - elevens[1 - of].rating[k]);
      if (const auto& at = elevens[of].at; std::find(at.begin(), at.end(), int(i)) != at.end()) {
        Team without = teams[of];
        without.roster.erase(without.roster.begin() + ptrdiff_t(i));
        loss = std::max(0, elevens[of].strength - eleven_of(w, t, without).strength);
      }
      all.emplace_back(gain + loss, teams[of].roster[i]);
    }
    std::stable_sort(all.begin(), all.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    return all;
  };
  const auto near_the_top = [&](const auto& all) { return all[normal_place(all.size(), 0, kTradeSpread, chance.unit())].second; };

  Trade out{.target = near_the_top(by_worth(1 - side)), .kept = near_the_top(by_worth(side))};
  // The weakest one whose position has more able players than places and one in reserve.
  Pool own;
  for (const uint32_t p : teams[side].roster) own.push_back(drawable(w, t, p));
  std::sort(own.begin(), own.end(), [](const Drawable& a, const Drawable& b) { return a.rating != b.rating ? a.rating < b.rating : a.id < b.id; });   // 0x140EA4330
  const auto spare = std::find_if(own.begin(), own.end(), [&](const Drawable& d) {
    const auto able = std::count_if(own.begin(), own.end(), [&](const Drawable& o) { return o.ability[size_t(d.position)] >= kAble; });
    const auto& needed = elevens[side].position;
    return able > std::count(needed.begin(), needed.end(), d.position) + 1;
  });
  constexpr uint32_t kOfTheWorst = 3;                        // 0x141563090, when there is none
  out.unwanted = spare != own.end() ? spare->player : own[chance.below(kOfTheWorst)].player;
  return out;
}

// 0x1414D5170, 0x1414D5940
TradeResult settle(const std::array<Trade, 2>& trades, std::array<Squad, 2>& squads) {
  TradeResult out;
  for (size_t side = 0; side < 2; ++side) {
    out.kept[side] = trades[1 - side].target == trades[side].kept;
    out.leaves[side] = out.kept[side] ? trades[side].unwanted : trades[1 - side].target;
  }
  const auto home = std::find(squads[0].begin(), squads[0].end(), out.leaves[0]), away = std::find(squads[1].begin(), squads[1].end(), out.leaves[1]);
  if (home != squads[0].end() && away != squads[1].end()) std::iter_swap(home, away);
  return out;
}

// 0x141563F20 in part. The squad's order, by position and then by rating, is as seen: the captain keeps his place number in the squad, and both captains of
// the match in the lab are who stands there then.
Team with_squad(const World& w, const DevelopmentTables& t, Team base, const Squad& squad) {
  constexpr int kSquadCap = 0x17;
  Pool all;
  for (const uint32_t p : squad) all.push_back(drawable(w, t, p));
  std::sort(all.begin(), all.end(), [](const Drawable& a, const Drawable& b) { return a.position != b.position ? a.position < b.position : better(a, b); });
  base.roster.clear();
  for (const Drawable& d : all) base.roster.push_back(d.player);
  rebuild_team_lineup(w, base, t.rating, kSquadCap, pes::match::kLineupRebuild, true);
  return base;
}

}  // namespace pes::ml
