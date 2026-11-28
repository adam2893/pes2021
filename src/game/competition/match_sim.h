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

// Match state for the knockout rules. leg = match +4 bits 28-29 (0 league, 1 and 2 cup legs; 2 = single tie or
// final per the redraw rule), first_leg = goals of the first leg (home side of this match first), when leg is 1.
struct MatchGoals {
  int home = 0, away = 0;        // +0x1C, +0x1F
  int et_home = 0, et_away = 0;  // +0x1D, +0x20
  int pen_home = 0, pen_away = 0;  // +0x1E, +0x21
};
struct TieRules {
  int leg = 0;
  bool extra_time = false;  // regulation +0x304 bit 4 (plus fixed cases for regs 10, 0x4E and 0x2B)
  bool penalties = false;   // regulation +0x304 bit 3
  bool away_goals = false;  // 0x14151BF40, not read
  int first_home = 0, first_away = 0;  // first-leg goals of this match's home and away side (leg != 0 and != 2)
};

// MatchSim_ResultAllowed (probable, read): leg 2 rejects a draw when the tie has extra time or penalties;
// other cup legs check the aggregate; league matches always pass.
bool result_allowed(const MatchGoals& g, const TieRules& t);

// MatchSim_ExtraTime (probable, read): both sides Below(3) into et_*; more goals wins; level -> penalties when
// the tie has them, else the home side gets one more. Returns the new outcome (kDraw = go to penalties).
// et_away_goals (0x144ADC450, read 2026-11-29: leg 1 and the regulation's +0x304 bit 6, except regs 10 and 0x4E in round 0x35;
// derived by the caller, not stored in TieRules): in leg 1 a level extra time with away goals (et_away != 0) is the away side's.
MatchOutcome extra_time(MatchGoals& g, const TieRules& t, Xorshift128& rng, bool et_away_goals = false);

// MatchSim_Penalties (probable, read): winner Below(1) (always 0: the home side), goals Below(5) + 4 clamped to
// 4..7, loser one less.
MatchOutcome penalties(MatchGoals& g, Xorshift128& rng);

}  // namespace pes::competition
