#pragma once
// Morale (+0x13C bits 18..24): what a match does to the players of both squads (MatchSim_PostMatchDraw 0x141508690), and ML_PostMatch_MoralePass
// (0x141321110) with the turn of a month and the lift a squad gets for a title or a promotion. The rolls of that pass are in run_day.
#include <cstdint>

#include "ml/ml_day.h"

namespace pes::ml {

// After a match, one player of either squad: `roll` is his Below(99). Who played may gain 1; who did not may lose 1, less often when the manager's club has
// no first use for him (its importance above 1.00; for the other side's players too, as in the original). With a row in the squad meter: - 1 when he
// played, + 1 when he did not and is still growing or in his prime; a row at 0 goes to 100 on the way down, as in the original.
void after_match_morale(World& w, const MlTables& t, uint32_t player, bool played, int roll);

// The same for a player the manager's club has on loan, who has no roll: his affection gains 2 when he played and loses 1 when his `team` had no place for
// him, not even on the bench. Nothing for anybody else.
void after_match_loan(World& w, const Match& m, const Team& team, uint32_t player, bool played);

// What a month does to a player of the manager's squad: his share of the club's matches against his importance to the team (team_importance: 1 first
// choice, 3 not needed). At most +3; a first choice who never plays loses 8, a player nobody needs 6 or 7.
int month_morale_step(uint32_t appearances, uint32_t matches, float importance);

// The first half of the pass, on the last stop of a month (window_month_turn): + 1 for every club player who is not on loan, then month_morale_step for
// the squad of the manager's club. The matches of the stop's own day count for no month, as in the original.
void month_turn_morale(World& w, const MlTables& t);

// The second half for one club of a match of today: what its whole squad gains when regulation `reg` is decided; 0 when it is not, or when the club has
// won nothing.
int title_morale(const World& w, const CompetitionTables& t, int reg, uint32_t team);

}  // namespace pes::ml
