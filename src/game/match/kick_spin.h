// The spin a player gives the ball in open play.
// Ports AnimePlayer_PlanKickSpin (0x140721800) with its caller 0x140721630.
// fidelity: exact against the original function run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include "match/kick_speed.h"
#include "match/set_piece.h"

namespace pes::match {

// To which side the kick should bend. The way round the opponents (0x1406D9A90) is a decision of the player and not made here.
enum class Bend : uint8_t { Any = 0, Left = 1, Right = 2, Other = 3, None = 5 };  // Left and Right: which is which is not established

struct KickSpinSetting {
  KickSpeedSetting speed;
  const Pitch& pitch;
  int attacks = 1;               // 1 or -1: the half with the goal the player shoots at
  float goal_distance = 0;       // metres, as the match keeps it for the player
  int32_t asked_bend = 0;        // of the wanted kick: 0 free, 1 or 2 one side
  bool cross = false;            // action code 19. Meaning not established
  uint8_t clip_touches = 0;      // how often the movement touches the ball (byte 1 of the animation description)
  Bend bend = Bend::None;        // chosen way round the opponents
  Vec3 limb;                     // metres per frame: the part that meets the ball
};

struct KickSpin {
  Vec3 spin;                   // revolutions per second relative to the flight: x forward roll, y to the side, z about the direction of the flight
  bool with_the_ball = false;  // of the speed limits, which are worked out on the way
};
KickSpin kick_spin(const Kicker& kicker, const KickSpinSetting& setting, MatchRandom& random);

// A spin of the world (radians per second) as such a relative one, for a flight in direction `heading` (0x140875970).
Vec3 relative_spin(const Vec3& spin, float heading);

}  // namespace pes::match
