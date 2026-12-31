#include "ml/training_view.h"

#include <algorithm>
#include <iterator>
#include <utility>

#include "ml/user_training.h"

namespace pes::ml::view {
namespace {

constexpr int kCaptaincy = 92, kAgeField = 45, kCaptainsAge = 25;   // the one skill with a condition on the age
constexpr int kMostSkills = 10;                                     // who has as many learns no other

const World::TrainingEntry* trainee(const World& w) {
  const auto e = std::find_if(w.training.begin(), w.training.end(), [](const auto& t) { return (t.ref >> 32) != 0 && t.skill >= 60 && t.skill < kNoSkill; });
  return e == w.training.end() ? nullptr : &*e;
}

}  // namespace

std::optional<Training> training_of(const World& w, uint32_t player) {
  const World::TrainingEntry* e = find_training_entry(w, player);
  if (!e) return std::nullopt;
  Training out{.kind = e->kind};
  std::copy(e->weights.begin(), e->weights.end(), out.points.begin());
  return out;
}

std::optional<int> training_arrows(const DevelopmentTables& t, size_t ability, const Training& training) {
  // Which slots count by the smaller steps is the original's choice: weak foot accuracy, form and resistance to injuries.
  constexpr size_t kWeakFootUsage = 25;
  if (ability == kWeakFootUsage) return std::nullopt;
  World::TrainingEntry e;
  std::copy(training.points.begin(), training.points.end(), e.weights.begin());
  const int step = ability > kWeakFootUsage ? 30 : 100;
  bool listed = false;
  const int amount = training_amount(&e, t.dev.ability_ids[ability], training.kind, true, t.training, &listed);
  if (!listed || amount < 0 || amount > 5 * step) return std::nullopt;
  return (amount + step - 1) / step;
}

std::vector<SkillCondition> skill_conditions(const DevelopmentTables& t, size_t skill) {
  using Kind = SkillCondition::Kind;
  const int id = t.dev.skill_ids[skill];
  std::vector<SkillCondition> out;
  if (id == kCaptaincy) out.push_back({Kind::age, kAgeField, kCaptainsAge});
  for (const auto& r : t.training.skill_needs) if (r[0] == id) out.push_back({Kind::ability, r[1], r[2]});
  for (const auto& r : t.training.skill_before) if (r[0] == id) out.push_back({Kind::skill, r[1], 1});
  return out;
}

std::vector<uint32_t> skill_candidates(const World& w, const DevelopmentTables& t, size_t skill) {
  const Team* club = w.user_team();
  if (!club) return {};
  const std::vector<SkillCondition> conditions = skill_conditions(t, skill);
  const auto now = skill_in_training(w, t);
  std::vector<uint32_t> out;
  for (const uint32_t p : club->roster) {
    const auto& f = w.dev[p].f;
    if (f[size_t(t.dev.skill_ids[skill])] != 0 || (now && now->skill == skill && now->player == p)) continue;
    if (std::count_if(t.dev.skill_ids.begin(), t.dev.skill_ids.end(), [&](int id) { return f[size_t(id)] != 0; }) >= kMostSkills) continue;
    if (std::all_of(conditions.begin(), conditions.end(), [&](const SkillCondition& c) { return f[size_t(c.field)] >= c.least; })) out.push_back(p);
  }
  return out;
}

int skill_days(const DevelopmentTables& t, size_t skill) { return t.training.skill_sessions[size_t(t.dev.skill_ids[skill] - 60)]; }

std::optional<SkillInTraining> skill_in_training(const World& w, const DevelopmentTables& t) {
  const World::TrainingEntry* e = trainee(w);
  const uint32_t player = e ? uint32_t(e->ref & 0xFFFF) : 0;
  if (!e || player >= w.players.size()) return std::nullopt;
  const auto id = std::find(t.dev.skill_ids.begin(), t.dev.skill_ids.end(), e->skill);
  if (id == t.dev.skill_ids.end()) return std::nullopt;
  const int days = std::max(skill_training_days(w, t, player, e->skill), 1), daily = std::max(10000 / days, 1), done = e->acc[size_t(e->skill)];
  const int left = days - done / daily;
  return SkillInTraining{player, size_t(id - t.dev.skill_ids.begin()), done < 10000 ? std::max(left, 1) : left};
}

std::vector<uint32_t> skill_command_texts(const DevelopmentTables& t, size_t skill) {
  static constexpr std::pair<int, uint32_t> kOwn[] = {{67, 17170849}, {104, 17170900}, {68, 17170837}, {69, 17170838}, {70, 17170839}, {105, 17170901},
                                                      {71, 17170840}, {72, 17170841},  {74, 17170842}, {98, 17170911}, {102, 1507763}};
  static constexpr int kByItself[] = {99, 75, 100, 101, 76, 77, 80, 81, 82, 83, 95, 84, 85, 86, 87, 88, 89, 90, 91, 103, 106, 107};
  constexpr uint32_t kNone = 17694876, kAutomatic = 17694877;
  const int id = t.dev.skill_ids[skill];
  for (const auto& [own, text] : kOwn) if (own == id) return {text};
  if (std::find(std::begin(kByItself), std::end(kByItself), id) != std::end(kByItself)) return {kNone, kAutomatic};
  return {kNone};
}

}  // namespace pes::ml::view
