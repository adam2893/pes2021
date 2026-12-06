#include "ml/user_training.h"

#include <algorithm>

#include "ml/dev_phase.h"
#include "team/rating.h"
#include "team/youth_intake.h"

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

namespace {
int style_key(const pes::team::DevSamplePlayer& d, const TrainingTables& tt) {  // PlayerDev_StyleKey (FUN_1414C0300)
  const uint32_t style = uint32_t(d.f[0x3B]);
  return style > 0x15 ? 0 : tt.style_keys[style];
}
}  // namespace

int training_default_kind(const pes::team::DevSamplePlayer& d, const TrainingTables& tt) {
  const int key = style_key(d, tt);
  if (key <= 0 || key > 21) return 0;
  switch (key) {  // the helper's pair table: the only keys whose kind differs
    case 14: return 15;
    case 15: return 17;
    case 17: return 18;
    case 18: return 14;
    default: return key;
  }
}

void training_cap_pairs(pes::team::DevSamplePlayer& d, const pes::team::DevTables& t, const TrainingTables& tt) {
  const int key = style_key(d, tt);
  for (const auto& row : tt.caps) {
    if (row[0] != key) continue;
    for (size_t j = 1; j < 5; ++j) raise_category_capped(d, t, row[j], 8);
    return;
  }
}

size_t training_evict_slot(const World& w, const std::vector<uint32_t>& occupants, uint32_t user_handle) {
  auto loaned = [&](uint32_t j) { return !w.players[j].post_draw; };  // +0x14A bit 0
  auto at_user = [&](uint32_t j) { return w.players[j].team0 == user_handle; };
  auto pick = [&](auto pred) { return size_t(std::find_if(occupants.begin(), occupants.end(), pred) - occupants.begin()); };
  size_t k = pick([&](uint32_t j) { return !at_user(j) && w.dev[j].state != 3 && !loaned(j); });
  if (k == occupants.size()) k = pick([&](uint32_t j) { return loaned(j) && w.players[j].loan_owner == user_handle; });
  if (k == occupants.size()) k = pick([&](uint32_t j) { return loaned(j) && at_user(j); });
  return k;
}

void training_remove(World& w, uint32_t idx) {
  if (const World::TrainingEntry* e = find_training_entry(w, idx)) w.training[size_t(e - w.training.data())] = World::TrainingEntry{};
}

bool training_init(World& w, uint32_t idx, const pes::team::SeasonDevTables& season_dev, const TrainingTables& tt, pes::competition::Xorshift128& rng,
                   std::string* issue) {
  if (idx >= w.players.size() || idx >= w.dev.size() || w.players[idx].id30 == 0) return false;  // an invalid ref: nothing
  const auto& f = w.dev[idx].f;
  const auto abilities = pes::team::youth_potential_ids(season_dev, f[0xD] != 0);  // MLUser_TrainingAbilityList(1), goalkeeper filter
  if (w.training.empty()) {  // a world without the table (synthetic): the game's draws are taken, nothing is stored
    for (size_t k = 0; k < abilities.size(); ++k) rng.below(10000);
    if (issue) *issue = "user training: the world holds no training table; a new entry's draws are discarded";
    return false;
  }
  World::TrainingEntry* e = const_cast<World::TrainingEntry*>(find_training_entry(w, idx));
  const bool made = e == nullptr;
  if (made) {  // MLUser_TrainingTable_Allocate: the first free slot, else the evicted one, else none (no entry, no draws)
    for (auto& s : w.training)
      if ((s.ref >> 32) == 0) { e = &s; break; }
    if (!e) {
      std::vector<uint32_t> occupants;
      for (const auto& s : w.training) occupants.push_back(uint32_t(s.ref & 0xFFFF));
      const Team* user = w.user_team();
      const size_t k = training_evict_slot(w, occupants, user ? user->handle : 0xFFFFFFFFu);
      if (k == occupants.size()) return false;
      e = &w.training[k];
    }
    *e = World::TrainingEntry{};  // MLUser_TrainingTable_FillEntry: the fill's zeros
    e->ref = uint64_t(w.players[idx].id30) << 32 | idx;
    for (int id : abilities) e->acc[size_t(id)] = int16_t(rng.below(10000));  // Accumulate from 0 by a value below 10000: no carry
    for (int k = 0; k < 13; ++k) {
      const int id = pes::team::position_field(k);
      if (f[size_t(id)] == 2) e->acc[size_t(id)] = 10000;
      else if (f[size_t(id)] == 1) e->acc[size_t(id)] = 5000;
    }
    for (size_t id = 60; id < e->acc.size(); ++id)
      if (f[id] != 0) e->acc[id] = 10000;
  }
  // MLUser_Training_SetKindWeights (its gate, MLUser_Training_KindGate, holds for any record with the key)
  e->weights = {};
  e->b103 = 5;
  e->b104 = 5;
  e->kind = training_default_kind(w.dev[idx], tt);
  e->style = style_key(w.dev[idx], tt);  // PlayerDev_StyleKey(record); +0x160 is not written here
  e->style_progress = e->style != 0 ? 0x28 : 0;
  return made;
}

}  // namespace pes::ml
