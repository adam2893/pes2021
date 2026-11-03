#include "competition/fixtures.h"

namespace pes::competition {

uint32_t league_round_count(uint32_t teams, uint32_t legs) {
  if (teams < 2) return 0;
  const bool odd = teams & 1;
  return (teams - (odd ? 0 : 1)) * legs;
}

RoundTable league_round_table(uint32_t teams, uint32_t legs, bool first_home) {
  if (teams < 2) return {};
  const uint32_t dummy = teams & 1;   // setup +0x44
  const uint32_t size = teams + dummy;  // setup +0x40
  RoundTable t(legs, std::vector<std::vector<Pairing>>(size, std::vector<Pairing>(size)));
  uint32_t h = first_home ? 1 : 0;
  for (uint32_t leg = 0; leg < legs; ++leg, h ^= 1) {
    auto& m = t[leg];
    const uint32_t rows = size;                  // rows of this leg
    const uint32_t base = (rows - 1) * leg;      // first round of the leg
    for (uint32_t i = 0; i + 1 < rows - dummy; ++i) {
      const uint32_t cols = size;
      for (uint32_t j = i + 1; j < cols - dummy; ++j) {
        uint32_t r;
        if (i == 0) {
          r = base + j - 1;
        } else if (j + 1 == cols) {
          const uint32_t prev = m[i][i - 1].round;
          r = prev == 55 ? 0 : prev + 1;
        } else {
          r = base - 1 + j + i;
        }
        if (r >= base - 1 + cols) r += 1 - cols;
        m[i][j].round = r;
        if (j + 1 == cols) {
          m[i][j].home = (i == 0 || i >= cols / 2) ? (h ^ 1) : h;
        } else {
          m[i][j].home = ((i + j) & 1) == 0 ? (h ^ 1) : h;
        }
        m[j][i].round = r;
        m[j][i].home = m[i][j].home == 0;
      }
    }
  }
  return t;
}

std::vector<RoundDate> big_league_calendar(std::span<const RoundDate> base, uint32_t teams,
                                           std::span<const int32_t> drop14, std::span<const int32_t> drop16,
                                           std::span<const int32_t> drop18) {
  std::vector<RoundDate> out(base.begin(), base.end());
  const std::span<const int32_t> drop = teams < 15 ? drop14 : teams < 17 ? drop16 : teams < 19 ? drop18
                                                                                             : std::span<const int32_t>{};
  if (drop.empty()) return out;  // the game renumbers anyway; base rounds are already 0..n-1
  for (int32_t r : drop)
    for (auto it = out.begin(); it != out.end(); ++it)
      if (it->round == r) { out.erase(it); break; }
  for (size_t k = 0; k < out.size(); ++k) out[k].round = int32_t(k);
  return out;
}

}  // namespace pes::competition
