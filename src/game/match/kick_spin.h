// The spin a player gives the ball in open play.
// Ports AnimePlayer_PlanKickSpin (0x140721800) with its caller 0x140721630.
// fidelity: exact against the original function run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include "match/kick_speed.h"
#include "match/set_piece.h"

namespace pes::match {

// To which side the kick should bend. The way round the opponents (0x1406D9A90) is a decision of the player and not made here.
enum class Bend : uint8_t { Any = 0, Left = 1, Right = 2, Other = 3, None = 5 };  // Left and Right: which is which is not established

// The player as he is while a kick is only considered: in the kick before, or with what the last one has left behind.
struct KickNow {
  Kicker kicker;
  Vec3 aim;                      // of the command he has or had
  float power = 0;
  int32_t asked_bend = 0;
  Vec3 limb;                     // see KickSpinSetting
  bool special_action = false;   // see KickSpeedSetting
  std::optional<uint8_t> opponent_strength;
};

struct KickSpinSetting {
  KickSpeedSetting speed;
  const Pitch& pitch;
  int attacks = 1;               // 1 or -1: the half with the goal the player shoots at
  float goal_distance = 0;       // metres from the ball to the goal he attacks, as the match keeps them
  int32_t asked_bend = 0;        // of the wanted kick: 0 free, 1 or 2 one side
  bool cross = false;            // action code 19. Meaning not established
  uint8_t clip_touches = 0;      // how often the movement touches the ball (byte 1 of the animation description)
  Bend bend = Bend::None;        // chosen way round the opponents
  Vec3 limb;                     // metres per frame: the part that meets the ball
  const KickNow* now = nullptr;  // for a kick that has not begun: some rules look at him as he is, not at the wanted kick
};

struct KickSpin {
  Vec3 spin;                   // revolutions per second relative to the flight: x forward roll, y to the side, z about the direction of the flight
  bool with_the_ball = false;  // of the speed limits, which are worked out on the way
};
KickSpin kick_spin(const Kicker& kicker, const KickSpinSetting& setting, MatchRandom& random);

// A spin of the world (radians per second) as such a relative one, for a flight in direction `heading` (0x140875970).
Vec3 relative_spin(const Vec3& spin, float heading);

}  // namespace pes::match
