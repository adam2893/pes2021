#include "team/regen.h"
#include <algorithm>

namespace pes::team {
namespace {
bool gk_skill(int id) { return id == 0x10 || (id >= 0x1C && id <= 0x1F); }
size_t age_column(int age, uint32_t word) {
  const int adj = int(int32_t(word << 4) >> 28);
  const int a = age - adj;
  return a <= 14 ? 0 : a >= 41 ? 25 : size_t(a - 15);
}
}  // namespace

uint32_t regen_reset(std::array<int32_t, kGetters>& f, int age, uint32_t word, const SeasonDevTables& dev, const RatingTables& rt,
                     const RegenTables& rg, int cls, competition::Xorshift128& rng, int rating_cond) {
  const bool gk_skills = f[0xD] != 0;
  auto limit = [](int v) { return v < 40 ? 40 : v > 99 ? 99 : v; };
  // 1. Back to 16: take away the expected development of every year from the current age down to 16 (float sums, in this order).
  for (size_t k = 0; k < size_t(kDevAbilities); ++k) {
    const int id = dev.ids[k];
    if (gk_skill(id) && !gk_skills) { f[size_t(id)] = 40; continue; }
    float sum = 0.0f;
    for (int a = age; a > 15; --a) {
      const int coef = dev.coef[k][age_column(a, word)];
      const float factor = float(coef < 0 ? (word >> 9 & 0xFF) : (word & 0x1FF)) / 100.0f;
      sum = sum + factor * float(coef);  // one product, then one sum
    }
    f[size_t(id)] = limit(f[size_t(id)] - int(sum / 1000.0f));
  }
  // 2. Twice: pull every ability by the gap between the target rating (from the potential, bits 17..23) and the position rating.
  auto rating = [&](int cond) {
    std::array<int32_t, kGetters> g = f;
    return float(position_rating(g, rt, 0xD, cond));
  };
  for (int pass = 0; pass < 2; ++pass) {
    const float pot = float(word >> 17 & 0x7F);
    float t1 = pot - 10.0f;
    float t2 = pot * 0.5f;
    t2 = t2 + 30.0f;
    float gap = t1 <= t2 ? t1 : t2;
    gap = gap - rating(2);
    for (size_t k = 0; k < size_t(kDevAbilities); ++k) {
      const int id = dev.ids[k];
      if (gk_skill(id) && !gk_skills) continue;
      int d;
      if (gap <= 0.0f) { float m = gap * -0.66f; m = m + 0.5f; d = -int(m); }
      else { float m = gap * 0.66f; m = m + 0.5f; d = int(m); }
      f[size_t(id)] = limit(f[size_t(id)] + d);
    }
  }
  // 3. The growth factor: gap to the target over the curve's growth coefficient at age 16, 0.5 .. 2.0.
  size_t row = 0;
  while (row < rg.curves.size() && rg.curve_pos[row] != f[0]) ++row;
  float coef16 = 0.0f;
  if (row < rg.curves.size()) coef16 = float(rg.curves[row][age_column(16, word)]);
  float ratio = (float(word >> 17 & 0x7F) - rating(rating_cond)) / coef16;
  if (!(ratio <= 2.0f)) ratio = 2.0f;
  float growth = 0.5f;
  if (growth <= ratio) growth = ratio;
  // 4. The age adjustment from the class row and one Below(100).
  cls = std::min(cls, 7);
  const int roll = int(rng.below(100));
  int sum = 0;
  uint32_t adj = 0;
  for (const auto& r : rg.rows) {
    if (r[0] != cls) continue;
    for (size_t j = 0; j < 11; ++j) {
      sum += r[j + 1];
      if (roll < sum) { adj = uint32_t(rg.adjust[j]) & 0xF; break; }
    }
  }
  const float scaled = growth * 100.0f;
  return adj << 24 | 0x8C00u | (word & 0xE0FE8C00u) | (uint32_t(int64_t(scaled)) & 0x1FF);
}

}  // namespace pes::team
