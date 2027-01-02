#include "ml/match_exchange.h"

#include <algorithm>
#include <stdexcept>
#include <string>

#include "ml/career_formations.h"
#include "ml/career_view.h"
#include "ml/ml_day_internal.h"
#include "ml/played_match.h"
#include "ml/regulation_queries.h"
#include "ml/squad.h"

namespace pes::ml {
namespace {

enum class Eleven : uint8_t { of_the_day, as_it_stands };

pes::match::SetupSide setup_side(const World& w, const DevelopmentTables& t, uint32_t team, int cap, Eleven eleven = Eleven::of_the_day) {
  const view::TeamView v = view::team_view(w, team);
  pes::match::SetupSide s;
  s.team = v.team;
  s.id = v.id;
  s.managed = v.managed;
  for (size_t k = 0; k < s.formation.size(); ++k) s.formation[k] = uint8_t(v.formation[k]);
  for (const uint32_t p : v.squad) {
    const view::PlayerView x = view::player_view(w, t, p);
    s.squad.push_back({p, x.id, x.fields, x.condition, x.stamina, x.days_injured == 0});
  }
  const Team* record = w.team_of(team);
  if (!record) return s;
  Team side = *record;
  if (eleven == Eleven::of_the_day && v.managed) {
    // The day step repaired his line-up when this day began (run_day); a career saved before it did so may still hold an injured starter.
    choose_team_lineup(w, side, t.rating, cap, true);
  } else if (eleven == Eleven::of_the_day) {
    auto sim = sim_team(w, side);
    sim.user_match = true;
    const auto places = pes::match::auto_lineup_slots(sim, t.rating, cap);
    std::transform(places.begin(), places.end(), side.slots.begin(), [](int k) { return k < 0 ? squad_detail::kEmpty : uint8_t(k); });
    finalise_lineup(w, side, sim, t.rating);
  }
  const auto in_squad = [&](uint8_t k) { return k < side.roster.size() ? int(k) : -1; };
  std::transform(side.slots.begin(), side.slots.end(), s.places.begin(), in_squad);
  s.captain = in_squad(side.captain);
  std::transform(side.tactics.takers.begin(), side.tactics.takers.end(), s.takers.emplace().begin(), in_squad);
  s.tactics = side.tactics.blocks;
  std::transform(side.tactics.joins.begin(), side.tactics.joins.end(), s.joins.begin(), in_squad);
  s.support = side.tactics.support;
  return s;
}

}  // namespace

int lineup_cap(const World& w, const Match& m) {
  constexpr int kFinal = 0x35;
  const World::RegWords* reg = reg_of(w, m.reg);
  return !reg || ((m.reg == 4 || m.reg == 6) && m.round == kFinal) ? 0x17 : int(reg->w304 >> 10 & 0x1F);
}

// Drawn when the match was filed, or the home team's own (0x14154ED60, read). The original draws one there as well when the home team's does not exist;
// here every team has one that does (career_teams.cpp).
int match_ground(const World& w, const Match& m) {
  const Team* host = w.team_of(m.home);
  return match_venue_needed(w, m) || !host ? m.venue : host->stadium;
}

pes::match::Setup match_setup(const World& w, const DevelopmentTables& t, const Match& m, uint64_t seed) {
  pes::match::Setup s;
  s.match = {m.record, m.date};
  s.sides = {setup_side(w, t, m.home, lineup_cap(w, m)), setup_side(w, t, m.away, lineup_cap(w, m))};
  s.competition = m.reg;
  s.round = m.round;
  s.rules = m.rules;
  s.extra_time_away_goals = detail::extra_time_away_goals(w, m);
  s.hour = m.hour;
  s.minute = m.minute;
  s.stadium = match_ground(w, m);
  s.night = m.night;
  s.length = w.preferences.match_minutes;
  s.level = w.preferences.match_level;
  if (&m == match_of_today(w)) {
    s.weather = w.match_weather.sky;
    s.weather_strength = w.match_weather.strength;
  }
  s.seed = seed;
  return s;
}

pes::match::Setup friendly_setup(const World& w, const DevelopmentTables& t, uint32_t home, uint32_t away, uint64_t seed) {
  constexpr int kSquad = 23;
  pes::match::Setup s;
  s.sides = {setup_side(w, t, home, kSquad, Eleven::as_it_stands), setup_side(w, t, away, kSquad, Eleven::as_it_stands)};
  s.seed = seed;
  return s;
}

pes::match::Report simulated_report(const pes::match::MatchGoalsOut& out, const Team& home, const Team& away) {
  pes::match::Report r;
  r.goals = out.goals;
  const auto side = [](const Team& team, const std::vector<int>& eleven, const std::vector<pes::match::EntryStats>& stats) {
    std::vector<pes::match::ReportPlayer> all;
    for (size_t k = 0; k < eleven.size(); ++k)  // shortcut: those substituted off are not kept by the simulation, who ends the match has its 90 minutes
      all.push_back({.player = team.roster[size_t(eleven[k])], .played = true, .minutes = 90, .goals = stats[k].goals, .assists = stats[k].assists,
                     .rating = stats[k].rating, .role = stats[k].role});
    return all;
  };
  r.players = {side(home, out.xi_home, out.stats_home), side(away, out.xi_away, out.stats_away)};
  return r;
}

pes::match::Report match_report(const Match& m) {
  pes::match::Report r;
  r.match = {m.record, m.date};
  r.goals = m.goals;
  r.goals.home = m.home_goals;
  r.goals.away = m.away_goals;
  if (m.has_result)
    for (size_t side = 0; side < 2; ++side)
      for (const Match::ResultEntry& e : m.result[side])
        if (const auto p = view::player_of(e.ref))
          r.players[side].push_back({.player = *p, .played = e.played, .minutes = e.minutes, .goals = e.goals, .assists = e.assists, .rating = e.rating, .role = e.role});
  return r;
}

void store_report(const World& w, Match& m, const pes::match::Report& r) {
  if (!r.finished) throw std::invalid_argument("a match report of a match that was broken off");
  if (r.goal_list) {
    int home = 0, away = 0;
    for (const auto& g : *r.goal_list) ++(g.side == 0 ? home : away);
    if (home != r.goals.home + r.goals.et_home || away != r.goals.away + r.goals.et_away) throw std::invalid_argument("a match report whose goals do not add up to its score");
  }
  for (const auto& side : r.players) {
    if (side.size() > pes::match::kReportPlayers) throw std::invalid_argument("a match report with " + std::to_string(side.size()) + " players for one side");
    for (const auto& p : side) if (!view::exists(w, p.player)) throw std::invalid_argument("a match report names player " + std::to_string(p.player));
  }
  m.home_goals = r.goals.home;
  m.away_goals = r.goals.away;
  m.goals = r.goals;
  for (size_t side = 0; side < 2; ++side) {
    m.lineup[side].clear();
    m.result[side] = {};
    for (size_t k = 0; k < r.players[side].size(); ++k) {
      const pes::match::ReportPlayer& p = r.players[side][k];
      if (p.played) m.lineup[side].push_back(p.player);
      m.result[side][k] = {uint64_t(w.players[p.player].id30) << 32 | p.player, p.minutes, p.rating, p.played, uint8_t(p.goals), uint8_t(p.assists), uint8_t(p.role)};
    }
  }
  m.has_result = true;
}

}  // namespace pes::ml
