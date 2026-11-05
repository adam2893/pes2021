#include "team/rating.h"

#include <algorithm>
#include <functional>

namespace pes::team {

int position_code(int reg) {
  static constexpr int m[12] = {0xc, 9, 10, 0xb, 5, 6, 7, 8, 4, 2, 3, 1};
  return reg >= 0 && reg < 12 ? m[reg] : 0;
}

int player_rating(const std::array<int32_t, kGetters>& g, const RatingTables& t) {
  const int pos = position_code(g[0]);
  std::array<int64_t, kGetters> a;
  a.fill(-1);
  a[0] = pos;
  for (size_t i = 0; i < t.pairs.size(); i += 2)
    if (t.pairs[i + 1] >= 0 && t.pairs[i + 1] < int(kGetters) && t.pairs[i] >= 0 && t.pairs[i] < int(kGetters))
      a[t.pairs[i + 1]] = g[t.pairs[i]];
  auto val = [&](int slot) -> int64_t {
    if (slot == 0x21) return (a[0x21] + a[0x25]) >> 1;
    if (slot == 0x22) return (a[0x26] + a[0x28] + a[0x27]) / 3;
    return slot >= 0 && slot < int(kGetters) ? a[slot] : 0xffffffffll;
  };
  const auto it = std::find(t.positions.begin(), t.positions.end(), pos);
  if (it == t.positions.end()) return 0x46;
  const size_t u = size_t(it - t.positions.begin());
  int64_t s = 0;
  for (size_t k = 0; k < t.slots.size(); ++k) {
    int64_t v = val(t.slots[k]);
    if (t.slots[k] != 0x24) v = v < 25 ? 1 : v - 25;
    s += int64_t(t.weights[u + 13 * k]) * v;
  }
  int64_t r = (s + 50) / 100 + t.bonus_natural[u];
  if (pos != 0xc) {
    int64_t sum = 0;
    for (int32_t k : t.slots22) sum += val(k);
    const int64_t t3 = sum * 100 / 22 + 50;
    r = ((t3 >= 0 && t3 < 10000 ? t.table[size_t(t3 / 100)] : 0x46) * 40 + 50 + r * 60) / 100;
  }
  return int(std::clamp<int64_t>(r, 40, 0x6d));
}

int team_rating(std::span<const uint8_t> ratings) {
  std::vector<int> v(ratings.begin(), ratings.end());
  if (v.size() < 40) v.resize(40, 0);
  std::sort(v.begin(), v.end(), std::greater<>());
  int sum = 0;
  for (int i = 0; i < 11; ++i) sum += v[i];
  const int q = sum / 11;
  return q > 98 ? 99 : std::max(q, 40);
}

}  // namespace pes::team
