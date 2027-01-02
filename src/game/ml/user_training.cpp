#include "ml/user_training.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

#include "ml/date.h"
#include "ml/dev_phase.h"
#include "ml/messages.h"
#include "ml/user_growth.h"
#include "ml/user_offer.h"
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

int training_kind_style(int kind) {
  if (kind < 1 || kind > 21) return 0;
  switch (kind) {
    case 15: return 14;
    case 17: return 15;
    case 18: return 17;
    case 14: return 18;
    default: return kind;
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
  auto loaned = [&](uint32_t j) { return on_loan(w.players[j]); };  // +0x14A bit 0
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

void user_player_gone(World& w, uint32_t idx) {
  training_remove(w, idx);
  w.squad_meter.erase(idx);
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

namespace {

World::TrainingEntry* own_entry(World& w, uint32_t player) { return const_cast<World::TrainingEntry*>(find_training_entry(w, player)); }

}  // namespace

bool training_kind_allowed(const World& w, uint32_t player, int kind, const TrainingTables& tt) {
  if (player >= w.dev.size() || kind < 0 || kind > 21) return false;
  return kind == 0 || std::any_of(tt.kind_positions.begin(), tt.kind_positions.end(),
                                  [&](const auto& row) { return row[0] == kind && w.dev[player].f[size_t(row[1])] > 0; });
}

bool set_training_kind(World& w, uint32_t player, int kind, const TrainingTables& tt) {
  World::TrainingEntry* own = own_entry(w, player);
  if (!own || !training_kind_allowed(w, player, kind, tt)) return false;
  own->kind = kind;
  return true;
}

bool set_focused_training(World& w, uint32_t player, const std::array<int, 7>& points) {
  World::TrainingEntry* own = own_entry(w, player);
  int left = kFocusPoints;
  for (const int p : points) {
    if (p < 0 || p > left) return false;
    left -= p;
  }
  if (!own) return false;
  own->kind = kFocusedTraining;
  for (size_t i = 0; i < points.size(); ++i) own->weights[i] = int8_t(points[i]);
  own->b103 = uint8_t(left);
  return true;
}

bool set_skill_training(World& w, uint32_t player, int field) {
  World::TrainingEntry* own = own_entry(w, player);
  if (!own || field < 60 || field > kNoSkill || (field != kNoSkill && w.dev[player].f[size_t(field)] != 0)) return false;
  for (auto& e : w.training) e.skill = kNoSkill;
  own->skill = field;
  return true;
}

void drop_skill_targets(World& w) {
  for (auto& e : w.training) {
    const uint32_t idx = uint32_t(e.ref & 0xFFFF);
    const Team* club = (e.ref >> 32) != 0 && idx < w.players.size() && w.players[idx].id30 == uint32_t(e.ref >> 32) ? w.team_of(w.players[idx].team0) : nullptr;
    if (!club || !club->user) e.skill = kNoSkill;
  }
}

int skill_training_days(const World& w, const DevelopmentTables& t, uint32_t player, int field) {
  const auto has_trait = [&](uint32_t idx, int trait) {
    const int phase = w.dev[idx].phase;
    if (!t.boost.complete() || phase <= 0 || phase >= 23) return false;
    const auto& traits = t.boost.traits[size_t(phase)];
    return std::find(traits.begin(), traits.end(), trait) != traits.end();
  };
  const Team* club = w.team_of(w.players[player].team0);
  const int days = t.training.skill_sessions[size_t(field - 60)] - (has_trait(player, 2) ? 10 : 0);
  return club && std::any_of(club->roster.begin(), club->roster.end(), [&](uint32_t p) { return has_trait(p, 3); }) ? days - 5 : days;
}

int skill_training_days_left(const World& w, const DevelopmentTables& t, const World::TrainingEntry& e) {
  const int days = std::max(skill_training_days(w, t, uint32_t(e.ref & 0xFFFF), e.skill), 1), daily = std::max(10000 / days, 1), done = e.acc[size_t(e.skill)];
  const int left = days - done / daily;
  return done < 10000 ? std::max(left, 1) : left;
}

namespace {
void tell(World& w, TrainingNews news) {
  if (w.training_news.size() >= kTrainingNews) w.training_news.erase(w.training_news.begin());
  w.training_news.push_back(news);
}
}  // namespace

void skill_training_step(World& w, const DevelopmentTables& t, uint32_t days) {
  for (auto& e : w.training) {
    const uint32_t idx = uint32_t(e.ref & 0xFFFF);
    if ((e.ref >> 32) == 0 || e.skill < 60 || e.skill >= kNoSkill || idx >= w.players.size() || w.players[idx].days_out != 0) continue;
    const int sessions = skill_training_days(w, t, idx, e.skill);
    if (sessions <= 0) return;  // no skill of the table is that short
    int16_t& done = e.acc[size_t(e.skill)];
    const int daily = 10000 / sessions, gain = daily * int(days);
    const bool rest_dropped = done + gain < 10000 && done + gain + daily > 10000;
    if (growth_accumulate(done, e.skill, rest_dropped ? 10000 - done : gain) == 0) return;
    w.dev[idx].f[size_t(e.skill)] = 1;
    World::Message m = player_message(w, msg::kSkillLearned, idx);
    m.w28 = uint16_t(e.skill);
    post_message(w, m);
    tell(w, {TrainingNews::SkillLearned, e.ref, e.skill});
    e.skill = kNoSkill;
    return;
  }
}

int training_points_roll(World& w, const TrainingTables& tt, uint32_t days, pes::competition::Xorshift128& rng, std::vector<std::string>* issues) {
  auto note = [&](const char* s) {
    if (issues && std::find(issues->begin(), issues->end(), s) == issues->end()) issues->push_back(s);
  };
  const Team* user = w.user_team();
  std::vector<uint64_t> list;
  for (auto& e : w.training) {
    if ((e.ref >> 32) == 0) continue;
    const uint32_t idx = uint32_t(e.ref & 0xFFFF);
    if (idx >= w.players.size() || idx >= w.dev.size() || w.players[idx].id30 != uint32_t(e.ref >> 32)) continue;
    if (!user || w.players[idx].team0 != user->handle) continue;  // MLUser_WeeklyStep_PlayerTest
    const int style = training_kind_style(e.kind);
    if (style == e.style) {
      if (style == 0) {
        e.style = 0;  // the qword at +0x158
        e.style_progress = 0;
        if (e.kind != 0) e.style_progress0 = 0;
      }
    } else {
      e.style = style;
      e.style_progress = 0;  // the qword at +0x15C
      e.style_progress0 = 0;
    }
    const int target = e.style;
    const auto& d = w.dev[idx];
    if (target == 0 || target == 22) {
      if (e.kind != 0 || style_key(d, tt) == 0) continue;
    } else if (e.kind == 0 && style_key(d, tt) == 0) {
      continue;
    }
    if (w.players[idx].days_out != 0) continue;  // record byte +0x148 (days out)
    const bool alt = e.kind == 0;
    const uint32_t progress = uint32_t(alt ? e.style_progress0 : e.style_progress);
    if (progress >= 0x28) {
      if (alt || style_key(d, tt) != target) list.push_back(e.ref);
      continue;
    }
    for (uint32_t k = 0; k < days; ++k) rng.below(100);  // the threshold's inputs are not modelled: the draws only
    note("user training: DailyPointsRoll progress below 40 (entry bytes +8..+0x15 and the match minutes not modelled): draws taken, progress left unchanged");
  }
  const uint32_t r = rng.below(100);
  if (list.empty() || r >= 50) return -1;
  const uint32_t n = uint32_t(list.size());
  uint32_t j = rng.below(n);
  if (j >= n) j = n - 1;
  const uint32_t idx = uint32_t(list[j] & 0xFFFF);
  const World::TrainingEntry* e = find_training_entry(w, idx);
  if (!e) return -1;
  w.dev[idx].f[0x3B] = e->style >= 0 && e->style < 0x16 ? tt.style_of_key[size_t(e->style)] : 0;
  tell(w, {TrainingNews::StyleLearned, e->ref, e->style});
  return int(idx);
}

void sort_training_news(World& w) {
  std::stable_sort(w.training_news.begin(), w.training_news.end(), [](const TrainingNews& a, const TrainingNews& b) { return a.kind < b.kind; });
}

void month_training_report(World& w, const DevelopmentTables& t) {
  const int next_month = date_month(w.date) % 12 + 1;
  for (World::TrainingEntry& e : w.training) {
    const uint32_t idx = uint32_t(e.ref & 0xFFFF);
    if ((e.ref >> 32) == 0 || idx >= w.players.size() || idx >= w.dev.size()) continue;
    const int now = offer_rating13(w, t, idx), old = std::exchange(e.month_rating, now);
    if (old == 0) continue;
    if (now != old) tell(w, {now > old ? TrainingNews::RatingUp : TrainingNews::RatingDown, e.ref, 0, old, std::abs(now - old)});
    if (e.skill == kNoSkill) continue;
    const uint32_t ends = date_from_day_number(day_number(w.date) + skill_training_days_left(w, t, e));
    if (date_month(ends) == next_month) tell(w, {TrainingNews::SkillSoon, e.ref, e.skill});
  }
}

}  // namespace pes::ml
