#include "ml/career_growth.h"

#include <algorithm>
#include <climits>
#include <vector>

// One rounding per float operation, as the game's single-precision code (no fused multiply-add).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

int64_t cvtt64(float f) { return f >= -9223372036854775808.0f && f < 9223372036854775808.0f ? int64_t(f) : INT64_MIN; }

// Player_AgeCurveHelper with 0x6C: the age-curve coefficient of the registered position at the age column (age minus the word's age
// adjustment: 0 at 14 or below, 25 at 41 or above); 0 when no row holds the position.
int curve_coefficient(const pes::team::RegenTables& t, int registered, int age, uint32_t word) {
  const int a = age - int(int32_t(word << 4) >> 28);
  const size_t col = a <= 14 ? 0 : a >= 41 ? 25 : size_t(a - 15);
  for (size_t r = 0; r < t.curves.size() && r < t.curve_pos.size(); ++r)
    if (t.curve_pos[r] == registered) return t.curves[r][col];
  return 0;
}

}  // namespace

uint32_t creation_growth_word(const pes::team::DevSamplePlayer& d, int age, uint32_t old_word, const pes::team::RatingTables& rating,
                              const pes::team::RegenTables& regen, const GrowthTables& t, pes::competition::Xorshift128& rng) {
  const int cls_field = d.f[0x30];
  const int cls = std::min(cls_field, 7);  // Player_ClassCapped
  std::array<int32_t, pes::team::kGetters> g;
  std::copy_n(d.f.begin(), g.size(), g.begin());
  const uint32_t r = uint32_t(pes::team::position_rating(g, rating, 0xD, 2)) & 0xFF;
  const uint32_t target = uint32_t(curve_coefficient(regen, d.f[0], age, old_word)) + r;
  uint32_t cap = 0x3C, low = 0x3C;
  if (uint32_t(cls_field) < 8) {
    cap = age < 27 ? t.caps[size_t(cls_field)][2] : t.caps[size_t(cls_field)][1];
    low = t.caps[size_t(cls_field)][0];
  }
  uint32_t pot = std::min(target, cap);
  if (pot < low) pot = low;
  float grow = 1.0f;
  if (age < 24 && pot != target) {
    grow = 2.0f;
    if (target != r) {
      const float num = float(pot) - float(r);
      const float den = float(target) - float(r);
      const float q = num / den;
      const float capped = q <= 2.0f ? q : 2.0f;
      grow = 0.5f <= capped ? capped : 0.5f;
    }
  }
  float decline = 0.7f;
  if (age > 29) {
    const float step = float(age - 30) * 0.05f;
    const float v = 1.0f - step;
    decline = !(0.5f <= v) ? 0.5f : v <= 0.7f ? v : 0.7f;
  }
  const int roll = int(rng.below(100));
  uint32_t adj = 0;
  int sum = 0;
  for (size_t j = 0; j < 11; ++j) {
    sum += t.weights[size_t(cls)][j];
    if (roll < sum) { adj = uint32_t(t.adjust[j]); break; }
  }
  const float dec100 = decline * 100.0f;
  const float grow100 = grow * 100.0f;
  return ((uint32_t(cvtt64(dec100)) & 0xFF) | (pot & 0x7F) << 8) << 9 | (uint32_t(cvtt64(grow100)) & 0x1FF) | (adj & 0xF) << 24;
}

void creation_growth(World& w, const MlTables& t, pes::competition::Xorshift128& rng) {
  for (size_t i = 0; i < w.players.size() && i < w.dev.size(); ++i) {
    Player& p = w.players[i];
    if (p.id30 == 0) continue;  // no valid ref: no draw
    p.growth = creation_growth_word(w.dev[i], p.age, p.growth, t.rating, t.regen, t.growth, rng);
    const int v = int(p.growth >> 24 & 0xF);
    p.age_adj = v >= 8 ? v - 16 : v;
  }
}

size_t creation_training_draws(const World& w, pes::competition::Xorshift128& rng) {
  const Team* user = w.user_team();
  if (!user) return 0;
  std::vector<uint32_t> order(user->roster);
  for (uint32_t i = 0; i < w.players.size(); ++i)
    if (w.players[i].id30 != 0 && !w.players[i].post_draw && w.players[i].loan_owner == user->handle) order.push_back(i);
  for (uint32_t i = 0; i < w.players.size() && i < w.dev.size(); ++i)
    if (w.players[i].id30 != 0 && w.dev[i].state == 3) order.push_back(i);
  constexpr size_t kEntries = 0x52, kAbilities = 28, kGoalkeeperAbilities = 5;
  std::vector<uint32_t> table;  // the occupied entries in slot order (an evicted entry's slot takes the new player)
  size_t evicted = 0;
  auto loaned = [&](uint32_t j) { return !w.players[j].post_draw; };  // +0x14A bit 0
  auto at_user = [&](uint32_t j) { return w.players[j].team0 == user->handle; };
  for (uint32_t i : order) {
    if (std::find(table.begin(), table.end(), i) != table.end()) continue;
    if (table.size() < kEntries) {
      table.push_back(i);
    } else {  // MLUser_TrainingTable_Allocate's eviction passes, each the first entry in slot order
      auto pick = [&](auto pred) { return std::find_if(table.begin(), table.end(), pred); };
      auto it = pick([&](uint32_t j) { return !at_user(j) && w.dev[j].state != 3 && !loaned(j); });
      if (it == table.end()) it = pick([&](uint32_t j) { return loaned(j) && w.players[j].loan_owner == user->handle; });
      if (it == table.end()) it = pick([&](uint32_t j) { return loaned(j) && at_user(j); });
      if (it == table.end()) continue;  // no entry: no draws
      *it = i;
      ++evicted;
    }
    const size_t n = kAbilities - (w.dev[i].f[0xD] != 0 ? 0 : kGoalkeeperAbilities);
    for (size_t k = 0; k < n; ++k) rng.below(10000);
  }
  return evicted;
}

}  // namespace pes::ml
