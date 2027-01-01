// The arm that reaches for an opponent: a second clip that plays on the arms alone while he runs beside somebody, holds him off, or leans on him.
// Source: PES2021.exe 1.01.00, 0x14080D210 (one frame, after the player's action), 0x140809070 (whether it begins), 0x14080D1C0 (the end).
// fidelity: compared with the original's functions (arm_check.py). Not ported, all of them clips over arms or body that no opponent causes: the gestures a
// decision asks for (pointing, calling, complaining), the call after a long ball of his team (7) and the goalkeeper's (22 to 27).
#pragma once

#include <cstdint>

#include "match/match_random.h"
#include "match/player_move.h"

namespace pes::match {

// The original's numbers.
enum class ArmUse : int32_t {
  none = 0,
  touches = 3,    // the opponent is close: an arm against him, a hand on him
  beside = 4,     // while he runs, or goes fast straight ahead
  with_ball = 8,  // dribbling or taking the ball
  kicking = 9,
  rests = 20,     // the arm goes back; for that long no other begins
  idles = 24      // a gesture of somebody who stands about; no opponent is needed
};
inline bool reaches(ArmUse use) { return use == ArmUse::touches || use == ArmUse::beside || use == ArmUse::with_ball || use == ArmUse::kicking; }  // 0x140808CF0

struct ArmReach {
  ArmUse use = ArmUse::none;
  int32_t clip = -1;
  int32_t mirrored = false;
  float seconds = 0;  // since it began, or since the last one ended
  float until = 0;
};

struct ArmSituation {
  const MoveSituation& around;      // `action`, `kmh` and `runner.work` of this frame, after his action
  Vec3 place, step;                 // before this frame's step, and the step of the last frame
  float facing = 0;
  float way = 0;                    // the way he is asked to go with the ball
  MoveState state = MoveState::standing;
  RunSet run_set = RunSet::normal;
  int32_t clip = 0;
  bool mirrored = false;
  int32_t touch = 0;                // number of the next touch in the clip
  int32_t ball_use = 13;            // as MoveNeighbour
  int32_t style = 0;                // MoveOrder::style
  float head = 1.8f;                // how high it is, metres
};

struct ArmStep {
  bool begins = false;              // a new clip, in a quarter of a second
  float ends_in = -1.0f;            // the clip goes in so many seconds; below 0: it does not end now
};
ArmStep reach_with_arm(ArmReach& arm, const ArmSituation& situation, MatchRandom& random);

}  // namespace pes::match
