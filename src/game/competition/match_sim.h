// ML quick-sim of a CPU-vs-CPU match: outcome and score. Ports MatchSim_DrawOutcome, MatchSim_DrawScore and
// MatchSim_FormationGoalBonus (confidence probable; addresses in db/seeds), as checked by
// src/tools/analysis/matchsim32.py.
// fidelity: exact on 292 of 292 probe 32 matches (outcome, goals and generator state between the two draws).
// The k path (formation bonus) is read but every probe 32 match had k = 0.
// Not ported: user-controlled sides (MatchSim_UserSideStrength), the kind 9 coach bonus, forced results
// (regulation +0x80 == 1), the redraw rule, extra time, penalties, squads, events and the post-match step.
#pragma once
#include <array>
#include <cstdint>
#include <utility>

#include "competition/league_order.h"

namespace pes::competition {

enum MatchOutcome : int { kHomeWin = 0, kAwayWin = 1, kDraw = 2 };

// One Below(100). d = |home - away| (byte). The stronger side (away on ties) wins below min(100, (d + 7) * 5);
// the next clamp(35 - 3d, 0, 100 - p) points are an upset; the rest is a draw.
MatchOutcome draw_outcome(uint8_t home_rating, uint8_t away_rating, Xorshift128& rng);

// Draw: both sides Below(3). Win: max = (k + 2) * 2 + margin / 13 (char arithmetic, at least 2), winner
// Below(max + 1) with 0 -> 1, loser Below(winner - 1) when winner > 1, equal and positive -> loser - 1.
// Returns {home goals, away goals}.
std::pair<int, int> draw_score(MatchOutcome outcome, uint8_t home_rating, uint8_t away_rating, int k, Xorshift128& rng);

// k from the winner's formation: the position codes of its 11 starters.
int formation_goal_bonus(const std::array<uint8_t, 11>& position_codes);

}  // namespace pes::competition
