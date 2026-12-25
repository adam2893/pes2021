// What the contact with the ball does to the command of a restart before the kick is chosen (0x1406E3210): the target moves by a random error, and
// the stick becomes lift and curl.
// fidelity: exact against the original function run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include "match/ball_contacts.h"
#include "match/kick_command.h"
#include "match/kick_motion.h"
#include "match/match_random.h"

namespace pes::match {

struct RestartAim {
  const Kicker& kicker;
  uint8_t place_kicking = 0;  // ability of the kicker
  int32_t team_level = 0;     // of the kicker's team, 0 to 6: more precise shots without power. Meaning not established
  Vec3 ball;
  const GoalFrame& goal;
  bool keeps_target = false;  // a penalty of the computer in a staged scene
};
// Changes nothing for other actions than penalties, goal kicks, free kicks, corners and quick restarts in the air or at the goal.
// Free kicks and corners without power have their target scattered; those with power get lift and curl from the stick, whose two axes are in
// `curl` and `forward` before.
void set_up_restart(KickCommand& command, const RestartAim& aim, MatchRandom& random);

}  // namespace pes::match
