#include "competition/match_sim.h"

namespace pes::competition {

MatchOutcome draw_outcome(uint8_t home_rating, uint8_t away_rating, Xorshift128& rng) {
  const bool away_strong = home_rating <= away_rating;
  const int d = uint8_t(away_strong ? away_rating - home_rating : home_rating - away_rating);
  int p = (d + 7) * 5;
  if (p > 100) p = 100;
  int u = 35 - 3 * d;
  if (u < 0) u = 0;
  else if (u > 100 - p) u = 100 - p;
  const int r = int(rng.below(100));
  if (r < p) return away_strong ? kAwayWin : kHomeWin;
  if (r < p + u) return away_strong ? kHomeWin : kAwayWin;
  return kDraw;
}

std::pair<int, int> draw_score(MatchOutcome outcome, uint8_t home_rating, uint8_t away_rating, int k, Xorshift128& rng) {
  if (outcome == kDraw) {
    const int g = int(rng.below(3));
    return {g, g};
  }
  const int margin = outcome == kHomeWin ? int(home_rating) - int(away_rating) : int(away_rating) - int(home_rating);
  int8_t mx = int8_t((k + 2) * 2 + margin / 13);
  if (mx < 2) mx = 2;
  int w = int(rng.below(uint32_t(mx + 1)));
  if (w == 0) w = 1;
  int l = w != 1 ? int(rng.below(uint32_t(w - 1))) : 0;
  if (w == l && l > 0) --l;
  return outcome == kHomeWin ? std::pair{w, l} : std::pair{l, w};
}

int formation_goal_bonus(const std::array<uint8_t, 11>& codes) {
  int ones = 0, mids = 0, fwds = 0;
  for (uint8_t c : codes) {
    if (c == 1) ++ones;
    else if (c >= 4 && c <= 8) ++mids;
    else if (c >= 9 && c <= 12) ++fwds;
  }
  int k = ones == 0 ? 2 : ones == 1 ? 1 : 0;
  if (mids <= 1) ++k;
  if (fwds >= 5) ++k;
  return k;
}

bool result_allowed(const MatchGoals& g, const TieRules& t) {
  if (t.leg == 2) return g.home != g.away || (!t.extra_time && !t.penalties);
  if (t.leg == 0) return true;
  // Aggregate: first leg (fh, fa from this match's point of view), this leg (home, away).
  auto winner = [](int a, int b) { return a > b ? 0 : a < b ? 1 : 2; };
  const int w1 = winner(t.first_home, t.first_away), w2 = winner(g.home, g.away);
  const int m1 = t.first_home > t.first_away ? t.first_home - t.first_away : t.first_away - t.first_home;
  const int m2 = g.home > g.away ? g.home - g.away : g.away - g.home;
  bool ok = false;
  if (w1 == w2 && w1 != 2) ok = true;
  else if (m1 == m2 && t.away_goals && t.first_home != g.away) ok = true;  // away goals differ
  if (g.home + t.first_home != g.away + t.first_away) ok = true;  // aggregate not level
  return ok;
}

MatchOutcome extra_time(MatchGoals& g, const TieRules& t, Xorshift128& rng, bool et_away_goals) {
  g.et_home = int(rng.below(3));
  g.et_away = int(rng.below(3));
  if (g.et_home > g.et_away) return kHomeWin;
  if (g.et_home < g.et_away || (t.leg == 1 && et_away_goals && g.et_away != 0)) return kAwayWin;
  if (t.penalties) return kDraw;
  g.et_home += 1;
  return kHomeWin;
}

MatchOutcome penalties(MatchGoals& g, Xorshift128& rng) {
  const int w = int(rng.below(1));  // always 0
  int p = int(rng.below(5)) + 4;
  if (p > 7) p = 7;
  if (w == 0) { g.pen_home = p; g.pen_away = p - 1; return kHomeWin; }
  g.pen_away = p;
  g.pen_home = p - 1;
  return kAwayWin;
}

}  // namespace pes::competition
