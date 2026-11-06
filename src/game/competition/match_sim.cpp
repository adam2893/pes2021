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

}  // namespace pes::competition
