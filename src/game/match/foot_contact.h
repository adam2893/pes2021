// The foot on the ball: what velocity and spin the ball takes when it is not met exactly in the middle.
// Ports Kick_ContactBall (0x140720AE0 with 0x1407212A0 and 0x140720BD0) and the limit of the offset (0x140840130).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include "match/ball_path.h"
#include "match/kick_motion.h"

namespace pes::match {

// Where the foot meets the ball, seen along the kick, as a share of the ball's radius. Up lifts the point of contact: the ball goes down.
struct BallOffset {
  float side = 0, up = 0;
};
// How far off the middle a movement can meet the ball. `pace`: km/h of the movement's next step.
BallOffset offset_limit(const KickMotion& motion, const BallPath& path, const BallWorld& world, float pace);

struct FootStroke {
  Vec3 velocity;             // metres per second: of the kick when the ball is met in the middle
  Vec3 spin;                 // as KickSpin::spin: what the kick is meant to give
  float turn = 0, tilt = 0;  // degrees: how far the foot moves aside of and above that direction
  float power = 1;           // share of the speed
  BallOffset offset;
};
struct StruckBall {
  Vec3 velocity;  // metres per second
  Vec3 spin;      // as KickSpin::spin
};
StruckBall strike(const FootStroke& stroke);

}  // namespace pes::match
