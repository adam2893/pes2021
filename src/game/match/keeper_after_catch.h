// A goalkeeper with the ball in his hands walks up in his area until he plays it: where to, how fast and what he looks at.
// Source: PES2021.exe 1.01.00, AfterCatchMove (0x1409E8880, 0x1409E8DE0, 0x1409E86C0; with a user 0x1409E8F50) and what AvoidArea does with him (0x142103A20, 0x142101BD0).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (keeper_after_catch_check.py). Not ported: the way to the team mate whom the team's plan
// names (slice D), and what he does while the ball is dead or a scene runs: he stays (the first of them goes by the restart, slice E).
#pragma once

#include "match/match_board.h"

namespace pes::match {

struct CaughtWay {
  Vec3 target, look_at;
  int32_t pace = 2;     // MoveOrder::speed
};
// `pace`: of the way that he is on (WayPlan::pace_now); `begun`: he has done this in the frame before.
CaughtWay way_after_catch(const MatchBoard& board, int32_t player, float attack_side, int32_t pace, bool begun);
// The same for a user who points his stick there.
CaughtWay way_by_stick(const MatchBoard& board, int32_t player, float attack_side, float direction, bool sprints);
// He stays 2 m inside his area and off his goal's line; somebody who is to stand further out walks in.
void keep_in_area(CaughtWay& way, const Vec3& place, float attack_side, const PitchMeasures& pitch);

}  // namespace pes::match
