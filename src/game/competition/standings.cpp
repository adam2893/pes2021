#include "competition/standings.h"

#include <algorithm>
#include <tuple>

namespace pes::competition {

namespace {
int match_points(int f, int a) { return f > a ? 3 : f == a ? 1 : 0; }
}  // namespace

uint32_t standings_mode(int reg, bool regulation_exists, uint32_t row_mode) {
  if (!regulation_exists) return 9;
  if (reg == 9 || reg == 0x4D || reg == 0x29 || reg == 0x68) return 1;
  return row_mode;
}

std::vector<int> standings_criteria(uint32_t mode) {
  static const std::vector<int> lists[9] = {
      {1, 9, 10, 2, 3, 13}, {1, 2, 3, 13}, {1, 8, 9, 11, 2, 3, 13}, {1, 8, 13}, {1, 2, 3, 8, 13},
      {1, 2, 5, 3, 8, 13},  {1, 2, 3, 12, 13}, {1, 2, 3, 4, 13}, {1, 5, 2, 3, 4, 6, 13}};
  return mode < 9 ? lists[mode] : std::vector<int>{kCriterionFallback};
}

namespace {

uint32_t team_id(uint32_t handle) { return handle >> 14; }

int stat_value(const CompetitionSlot& s, int c) {
  switch (c) {
    case 1: return s.points;
    case 2: return s.goals_for - s.goals_against;
    case 3: return s.goals_for;
    case 4: return s.away_goals;
    case 5: return s.wins;
    case 6: return s.away_wins;
    default: return s.draws;  // 7
  }
}

// Competition_Standings_HeadToHead (0x140FC8AA0) and helpers: the club's results against the other clubs of the run.
int head_to_head(int c, uint32_t team, const std::vector<StandingsRow>& run, const std::vector<HeadToHeadMatch>& matches) {
  int v = 0;
  for (const HeadToHeadMatch& m : matches) {
    const bool home = team_id(m.home) == team_id(team), away = team_id(m.away) == team_id(team);
    if (!home && !away) continue;
    const uint32_t opp = team_id(home ? m.away : m.home);
    bool in_run = false;
    for (const StandingsRow& r : run) in_run |= team_id(r.team) == opp && opp != team_id(team);
    if (!in_run) continue;
    const int gs = home ? m.home_goals : m.away_goals, gc = home ? m.away_goals : m.home_goals;
    if (c == 8) v += match_points(gs, gc);
    else if (c == 9) v += gs - gc;
    else if (c == 10) v += away ? gs : 0;
    else v += gs;  // 11
  }
  return v;
}

void sort_run(std::vector<StandingsRow>& rows, size_t first, size_t last, size_t level, int pos0, const std::vector<int>& crit,
              const std::vector<HeadToHeadMatch>& matches, SortReport& report) {
  const int c = level < crit.size() && level < 10 ? crit[level] : 14;
  if (c == kCriterionDateRule) { ++report.date_rule_runs; return; }
  if (c >= 1 && c <= 11) {
    const std::vector<StandingsRow> run(rows.begin() + long(first), rows.begin() + long(last) + 1);
    std::vector<int> v;
    for (const StandingsRow& r : run) v.push_back(c <= 7 ? stat_value(r.stats, c) : head_to_head(c, r.team, run, matches));
    int prev = 0x7FFFFFFF, p = pos0, idx = pos0;
    for (size_t s = first; s <= last; ++s) {
      size_t best = s;
      for (size_t k = s + 1; k <= last; ++k) if (v[best - first] < v[k - first]) best = k;
      std::swap(rows[s], rows[best]);
      std::swap(v[s - first], v[best - first]);
      if (v[s - first] < prev) { p = idx; prev = v[s - first]; }
      rows[s].position = p;
      ++idx;
    }
    for (size_t s = first; s <= last;) {
      size_t e = s;
      while (e + 1 <= last && rows[e + 1].position == rows[s].position) ++e;
      if (e != s) sort_run(rows, s, e, level + 1, rows[s].position, crit, matches, report);
      s = e + 1;
    }
    return;
  }
  // 13 or past the list: selection by (control byte, 0xFF last; team id), positions unchanged. The keys are unique per club.
  for (size_t s = first; s < last; ++s) {
    size_t best = s;
    for (size_t k = s + 1; k <= last; ++k) {
      const auto key = [](const StandingsRow& r) { return std::make_pair(int(r.control), team_id(r.team)); };
      if (key(rows[k]) < key(rows[best])) best = k;
    }
    std::swap(rows[s], rows[best]);
  }
}

}  // namespace

SortReport sort_standings(std::vector<StandingsRow>& rows, const std::vector<int>& criteria, const std::vector<HeadToHeadMatch>& matches) {
  SortReport report;
  if (!rows.empty()) sort_run(rows, 0, rows.size() - 1, 0, 1, criteria, matches, report);
  return report;
}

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
