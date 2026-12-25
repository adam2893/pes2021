// How slow and how fast a player can kick with the chosen movement.
// Ports AnimePlayer_GetKickTopSpeed (0x14071ECF0).
// fidelity: exact against the original function run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <optional>

#include "match/kick_motion.h"
#include "match/match_random.h"

namespace pes::match {

struct SpeedLimits {
  float least = 0, most = 0;  // km/h
};
struct KickSpeedSetting {
  const BallPath& path;
  const BallWorld& world;
  Vec3 aim;
  float power = 0;                                 // of the command, 0 to 1
  bool special_action = false;                     // of the ball (ball_path.h), as the path keeps it
  std::optional<uint8_t> opponent_strength;        // of the opponent who presses the player
};
struct KickSpeed {
  SpeedLimits limits;
  bool with_the_ball = false;  // a full shot that gains from the ball's own speed: the poor contact rules and the shot treat it differently
};

// `limits` is returned unchanged for a movement the table does not know.
KickSpeed kick_speed(const Kicker& kicker, const SpeedLimits& limits, const KickSpeedSetting& setting, MatchRandom& random);

}  // namespace pes::match
