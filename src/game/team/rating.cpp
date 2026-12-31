#include "team/rating.h"

#include <algorithm>
#include <functional>

namespace pes::team {

int position_code(int reg) {
  static constexpr int m[12] = {0xc, 9, 10, 0xb, 5, 6, 7, 8, 4, 2, 3, 1};
  return reg >= 0 && reg < 12 ? m[reg] : 0;
}

int rating_at_code(const std::array<int32_t, kGetters>& g, const RatingTables& t, int code) {
  std::array<int64_t, kGetters> a;
  a.fill(-1);
  a[0] = position_code(g[0]);
  for (size_t i = 0; i < t.pairs.size(); i += 2)
    if (t.pairs[i + 1] >= 0 && t.pairs[i + 1] < int(kGetters) && t.pairs[i] >= 0 && t.pairs[i] < int(kGetters))
      a[t.pairs[i + 1]] = g[t.pairs[i]];
  auto val = [&](int slot) -> int64_t {
    if (slot == 0x21) return (a[0x21] + a[0x25]) >> 1;
    if (slot == 0x22) return (a[0x26] + a[0x28] + a[0x27]) / 3;
    return slot >= 0 && slot < int(kGetters) ? a[slot] : 0xffffffffll;
  };
  const auto it = std::find(t.positions.begin(), t.positions.end(), code);
  if (it == t.positions.end()) return 0x46;
  const size_t u = size_t(it - t.positions.begin());
  int64_t s = 0;
  for (size_t k = 0; k < t.slots.size(); ++k) {
    int64_t v = val(t.slots[k]);
    if (t.slots[k] != 0x24) v = v < 25 ? 1 : v - 25;
    s += int64_t(t.weights[u + 13 * k]) * v;
  }
  int64_t r = (s + 50) / 100;
  if (a[0] == code) {
    r += t.bonus_natural[u];
  } else {
    const int idx = code + 1;  // 0x141E5B480: flag slot of the code
    if (idx < 0x29 && a[idx] >= 0 && a[idx] < 2) {
      if (a[idx] == 1 && !t.bonus_canplay.empty()) r += t.bonus_canplay[u];
    } else if (!t.bonus_nopos.empty()) {
      r += t.bonus_nopos[u];
    }
  }
  if (a[0] == code && code != 0xc) {
    int64_t sum = 0;
    for (int32_t k : t.slots22) sum += val(k);
    const int64_t t3 = sum * 100 / 22 + 50;
    r = ((t3 >= 0 && t3 < 10000 ? t.table[size_t(t3 / 100)] : 0x46) * 40 + 50 + r * 60) / 100;
  }
  return int(std::clamp<int64_t>(r, 40, 0x6d));
}

int player_rating(const std::array<int32_t, kGetters>& g, const RatingTables& t) {
  return rating_at_code(g, t, position_code(g[0]));
}

int position_field(int raw_pos) {
  static constexpr int kPosField[13] = {13, 10, 11, 12, 6, 7, 8, 9, 5, 3, 4, 2, 1};  // 0x142978F90
  return raw_pos >= 0 && raw_pos < 13 ? kPosField[raw_pos] : -1;
}

int position_flag(const std::array<int32_t, kGetters>& g, int raw_pos) {
  const int f = position_field(raw_pos);
  return f >= 0 ? g[size_t(f)] : 0;
}

int position_rating(const std::array<int32_t, kGetters>& g, const RatingTables& t, int raw_pos, int cond) {
  int r = rating_at_code(g, t, position_code(raw_pos == 0xd ? g[0] : raw_pos));
  if (cond != 2) {
    static constexpr float kFactor[5] = {-0.10f, -0.05f, 0.0f, 0.05f, 0.10f};  // 0x14297BE50, 0x142588200
    if (cond >= 0 && cond < 5) r = uint8_t(r + int(float(uint8_t(r)) * kFactor[cond]));
    r = r < 0x28 ? 0x28 : std::min(r, 0x6d);
  }
  return r;
}

int taker_score(int role, const std::function<int32_t(int field)>& value, const RatingTables& t) {
  static constexpr int kStat[7] = {13, 20, 20, 21, 21, 22, 12};
  float averaged = 0, added = 0;
  int terms = 0;
  for (const StatTerm& x : t.stat_terms) {
    if (x.stat != kStat[role]) continue;
    const float part = float(uint32_t(value(x.field))) * x.weight;
    if (x.added) added += part;
    else averaged += part, ++terms;
  }
  if (terms) averaged /= float(terms);
  return std::clamp(int(uint8_t(int64_t(added + averaged + 0.5f))), 40, 99);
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
