// Whether a player may go for the ball now, to take it: one that is nobody's, or an opponent's off his feet. A movement for it must still be found (trap_rules.h).
// Source: PES2021.exe 1.01.00, 0x1409F8220 with 0x1409FA400 and 0x1409FA520 (whose ball it is, restarts), 0x1409FA720 (how long after the last touch, and the others at the ball) and
// 0x1409F9600 (an opponent's ball: takes_without_tackle()).
// fidelity: ported for a player whom a user steers, in open play; compared with the original function (self_tackle_check.py). Not included: message 0x3A, which lifts the rule that a kick on
// its way is finished first; the first touch asked for with action 93 (0x1409FBB40); the phases of a restart; what only the computer asks for.
#pragma once

#include <cstdint>

#include "match/match_board.h"
#include "match/tackle_choice.h"
#include "match/trap_choice.h"

namespace pes::match {

struct BallHistory;

struct TakingSituation {
  const MatchBoard& board;
  const BallHistory& history;
  const TackleConstants& tackling;
  const TrapConstants& trapping;
  int32_t player = 0;
  int32_t ball_winning = 40;         // ability 30
  int32_t soonest = 17;              // match frames until he could take it (TrapRules::soonest)
  int32_t owner_ball_use = 13;       // MoveNeighbour::ball_use of him who has it
  float ball_way = 0;                // direction of its flight
  float side = 1;                    // where his team attacks: 1 or -1
  bool keeper_holds = false;         // a goalkeeper has it, in his hands
  bool keeper_claims = false;        // KeeperPlay::claims of his side
};
bool may_take_ball(const TakingSituation& situation);

}  // namespace pes::match
