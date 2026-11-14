#include "competition/standings.h"

#include <algorithm>
#include <tuple>

namespace pes::competition {

namespace {
int match_points(int f, int a) { return f > a ? 3 : f == a ? 1 : 0; }
}  // namespace

std::vector<StandingRow> league_table(const std::vector<PlayedMatch>& matches, TieBreak rule) {
  std::vector<StandingRow> rows;
  auto row = [&](uint32_t t) -> StandingRow& {
    for (StandingRow& r : rows) if (r.team == t) return r;
    rows.push_back({t});
    return rows.back();
  };
  for (const PlayedMatch& m : matches) {
    StandingRow& h = row(m.home);
    h.played++; h.goals_for += m.home_goals; h.goals_against += m.away_goals; h.points += match_points(m.home_goals, m.away_goals);
    StandingRow& a = row(m.away);
    a.played++; a.goals_for += m.away_goals; a.goals_against += m.home_goals; a.points += match_points(m.away_goals, m.home_goals);
  }
  auto points_of = [&](uint32_t t) { for (const StandingRow& r : rows) if (r.team == t) return r.points; return -1; };
  std::vector<int> h2h(rows.size(), 0), h2h_gd(rows.size(), 0);
  if (rule != TieBreak::GoalDifference)
    for (size_t i = 0; i < rows.size(); ++i)
      for (const PlayedMatch& m : matches) {
        const bool home = m.home == rows[i].team, away = m.away == rows[i].team;
        if (!home && !away) continue;
        const uint32_t other = home ? m.away : m.home;
        if (points_of(other) != rows[i].points) continue;
        h2h[i] += home ? match_points(m.home_goals, m.away_goals) : match_points(m.away_goals, m.home_goals);
        h2h_gd[i] += home ? m.home_goals - m.away_goals : m.away_goals - m.home_goals;
      }
  std::vector<size_t> order(rows.size());
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  auto key = [&](size_t i) {
    const StandingRow& r = rows[i];
    return std::make_tuple(-r.points, -h2h[i], rule == TieBreak::HeadToHeadGoals ? -h2h_gd[i] : 0, -(r.goals_for - r.goals_against), -r.goals_for);
  };
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return key(a) < key(b); });
  std::vector<StandingRow> out;
  for (size_t i : order) out.push_back(rows[i]);
  return out;
}

}  // namespace pes::competition
