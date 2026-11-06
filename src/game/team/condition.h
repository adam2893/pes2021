// ML daily condition pass and the two stamina rules. fidelity: exact for the condition draw (replayed against
// tests/behaviour/competition/condition_run38.txt and _run39.txt); stamina rules by read and unit values only.
#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include "competition/league_order.h"

namespace pes::team {

struct ConditionInput {
  int stamina;  // 0..100
  int field28;  // 0..7
};

// ML_Condition_UpdateTeam: new condition level 0..4 per player, in roster order; the up/down counters are per call.
std::vector<int> update_team_condition(std::span<const ConditionInput> roster, competition::Xorshift128& rng);

// Player_RecoverStamina: stamina after `days` days of rest, integer division, capped at 100.
int recover_stamina(int stamina, int field27, int days);

// Player_PostMatchStaminaLoss: stamina after `minutes` played (goalkeepers lose 9/10 of the outfield loss).
int post_match_stamina(int stamina, int minutes, bool goalkeeper);

}  // namespace pes::team
