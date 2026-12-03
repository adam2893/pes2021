#include "ml/user_training.h"

#include "ml/dev_phase.h"

// Each float operation is its own statement, as the game's single-precision code rounds after every operation (no fused multiply-add).
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {

const World::TrainingEntry* find_training_entry(const World& w, uint32_t idx) {
  if (idx >= w.players.size() || w.players[idx].id30 == 0) return nullptr;
  for (const auto& e : w.training)
    if ((e.ref & 0xFFFF) == idx && uint32_t(e.ref >> 32) == w.players[idx].id30) return &e;
  return nullptr;
}

int training_amount(const World::TrainingEntry* e, int ability, int kind, bool raw, const TrainingTables& tt, bool* listed) {
  if (listed) *listed = false;
  if (!raw && kind == 0x1E && e) kind = e->kind;
  int mult = 1;
  std::array<int, 7> weights{};
  if (e) {
    if (kind == 0x16) for (size_t i = 0; i < 7; ++i) weights[i] = e->weights[i];
    else if (kind >= 0x17 && kind <= 0x1D) mult = e->weights[size_t(kind - 0x17)];
  }
  int sum = 0;
  for (const auto& r : tt.amounts) {
    if (r[0] != ability) continue;
    if (listed) *listed = true;
    if (r[1] == kind) sum += r[2] * mult;
    else if (kind == 0x16 && r[1] >= 0x17 && r[1] <= 0x1D) sum += weights[size_t(r[1] - 0x17)] * r[2];
  }
  return sum;
}

void training_apply(pes::team::DevSamplePlayer& d, const World::TrainingEntry* e, const pes::team::DevTables& t, const TrainingTables& tt) {
  if (!e) return;
  static constexpr int kWeight[4] = {8, 7, 6, 5};
  for (const auto& en : t.entries) {
    const int slot = en[0] < 0x1D ? en[0] : 0x1A;  // FUN_1414C0180
    const int a = training_amount(e, t.ability_ids[size_t(slot)], 0x1E, false, tt);
    if (a == 0) continue;
    for (size_t j = 0; j < 4; ++j) {
      const int c = en[2 + j];
      if (c >= 8) continue;
      float f = 1.0f;
      for (const auto& r : t.rows)
        if (r.cat == c) { f = r.factor[0]; break; }
      float x = float(kWeight[j]) * float(a / 100);  // NOLINT(bugprone-integer-division): the game divides as integers first
      x = x * f;
      x = x * tt.apply_scale;
      if (x < 0.0f) x = x - 0.5f;  // comiss 0, x; jbe: 0 <= x and unordered take +0.5
      else x = x + 0.5f;
      const int32_t v = x >= -2147483648.0f && x < 2147483648.0f ? int32_t(x) : INT32_MIN;  // cvttss2si
      raise_category_capped(d, t, c, int8_t(uint8_t(uint32_t(v))));
    }
  }
}

void training_cap_pairs(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t, const TrainingTables& tt) {
  const uint32_t style = uint32_t(d.f[0x3B]);
  const int key = style > 0x15 ? 0 : tt.style_keys[style];  // FUN_1414C0300
  for (const auto& row : tt.caps) {
    if (row[0] != key) continue;
    for (size_t j = 1; j < 5; ++j) raise_category_capped(d, t, row[j], 8);
    return;
  }
}

}  // namespace pes::ml
