// How a player comes to his place: near it he slows to a jog and then to a walk and turns his eyes to where he is to look. The more the play passes him by, the sooner.
// Source: PES2021.exe 1.01.00, 0x1405BE2E0. The part that all decisions share (0x1405141F0) asks for it where the decision allows it (slot 9 of its table; a goalkeeper who keeps his place).
// fidelity: exact against the original function run in the emulation oracle (ease_off_check.py). Not included: a tired player far from the play, who runs instead of going with his eyes on
// it (0x1405BE1B0; the match state keeps no strength left), and the referee.
#pragma once

#include <cstdint>

#include "match/match_board.h"

namespace pes::match {

struct ComesToPlace {
  int32_t player = 0;
  Vec3 target, looks_at;
  float metres = 0.0f;                       // of his way there; straight on: from his place to the target
  int32_t pace_now = 0;                      // WayPlan::pace_now()
  int32_t work = 0;                          // his decision of the last frame, the original's numbers
  bool side_has = false;                     // his side has the ball
  bool first = false;                        // of his side at a ball that is nobody's
  float attack_side = 1.0f;                  // the way his side plays, as a sign of x
};
void ease_off(const MatchBoard& board, const ComesToPlace& he, int32_t& action, int32_t& pace);

}  // namespace pes::match
