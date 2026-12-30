// What the original's training pages show beside the values of the players (ml/player_card.h) and change through ml/user_training.h: how strongly a
// training acts on each ability, and for a skill the days it takes, its conditions and who meets them.
// Read from the Windows binary (FINDINGS 2026-12-30, training); compared with captures and with what the original offers in one career.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/career_view.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

inline constexpr int kFullBar = 9999;            // of an ability's progress on the training page

struct Training { int kind = 0; std::array<int, 7> points{}; };   // kFocusedTraining: with the points on its areas
std::optional<Training> training_of(const World& w, uint32_t player);   // none: he is not trained by the manager
// The arrows beside an ability (by DevTables::ability_ids), 0 to 5, for a player trained that way; none: no training acts on it (0x140B38000).
std::optional<int> training_arrows(const DevelopmentTables& t, size_t ability, const Training& training);

// By DevTables::skill_ids, as the page lists them.
struct SkillCondition {
  enum class Kind : uint8_t { age, ability, skill } kind;   // older than `least`; the ability `field` at `least`; has the skill `field`
  int field = 0, least = 0;
};
std::vector<SkillCondition> skill_conditions(const DevelopmentTables& t, size_t skill);   // 0x140BAD7B0
// The players of the manager's club who may learn it, in the order of its roster, without the one who does (0x141533CE0).
std::vector<uint32_t> skill_candidates(const World& w, const DevelopmentTables& t, size_t skill);
struct SkillInTraining { uint32_t player = 0; size_t skill = 0; int days_left = 0; };
std::optional<SkillInTraining> skill_in_training(const World& w, const DevelopmentTables& t);   // the club trains one at a time
int skill_days(const DevelopmentTables& t, size_t skill);
// Texts of the game: how a skill is used, one line each (0x140BAE8B0).
std::vector<uint32_t> skill_command_texts(const DevelopmentTables& t, size_t skill);

}  // namespace pes::ml::view
