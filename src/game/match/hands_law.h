// Whether the laws let a goalkeeper take the ball with his hands: not from a pass by the foot of a team-mate, and not again after he has let go of it.
// Source: PES2021.exe 1.01.00, 0x1404AEB60 with 0x1404C0930, 0x1404C0A40 and 0x1404C8D70.
// fidelity: exact against the original function run in the emulation oracle, with made-up situations (hands_law_check.py).
#pragma once

#include "match/match_state.h"
#include "match/pitch_measures.h"

namespace pes::match {

struct HandsLaw {
  int32_t keeper = 0;                        // number of the player
  float attack_side = 1;                     // 1 or -1, as KeeperSight's
  Vec3 place, ball;
  const PitchMeasures& pitch;
  const BallHistory& history;
  int32_t phase = 1;                         // of the match, the original's numbers
  bool no_steps = false;                     // as StepSituation
};

// What the referee keeps of it from frame to frame.
struct HandsAllowed {
  int32_t let_go = kNoPlayer;                // he has sent the ball away out of his hands, and nobody else has touched it
  int32_t handles = false;                   // he may use his hands,
  int32_t picks_up = false;                  // and the ball is in his penalty area
};

// Once a frame, for each goalkeeper.
void judge_hands(HandsAllowed& allowed, const HandsLaw& s);

}  // namespace pes::match
