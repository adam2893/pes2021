// A new flight: from the speed and spin a kick gives to the state the path starts with.
// Ports Ball_Launch (0x140874860) with the rebound off a body (0x140875170, 0x140875580, 0x140875A10), the spin list of a no-spin flight
// (0x14086C1A0) and Ball_ApplyKick (0x140870A40).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once
#include <array>

#include "match/ball_path.h"

namespace pes::match {

// How a body met the ball. Both effects use the ball's present path: the way it comes in.
struct BodyContact {
  float deflection = 0;         // above 0 the ball leaves between the wanted direction (0) and the one it bounces off the body with (1)
  Vec3 body_normal;             // of the surface that met the ball
  Vec3 body_velocity;           // metres per frame
  float spin_transfer = 0;      // share of the spin a bounce off the body gives, added to the wanted spin
  bool real_kick_only = false;  // the spin is not added when the match only tries out a kick
  std::array<uint8_t, 3> unused{};  // no padding: the record is part of the match state
};

// Speed and spin (radians per second) of a ball that bounces off a moving body. `contact_normal` splits the relative speed: the part along the
// surface is kept by `slide`, the other one returned by `bounce`. `push` is the share of the body's own speed the ball takes over.
struct Rebound {
  Vec3 velocity, spin;
};
Rebound rebound(const Vec3& body_normal, const Vec3& contact_normal, const Vec3& ball_velocity, const Vec3& body_velocity, float slide,
                float bounce, float push, float spin_kept, const Vec3& ball_spin);

// The velocity of the ball after a bounce off the body, metres per second. 0x140875580
Vec3 velocity_off_body(const BodyContact& contact, const BallPath& path, const BallWorld& world);
// The spin a bounce off the body gives the ball that leaves with `velocity` (metres per second): radians per second, at most eight revolutions. 0x140875A10
Vec3 spin_off_body(const Vec3& velocity, const BodyContact& contact, const BallPath& path, const BallWorld& world, float spin_kept = 0.2f);

// The state at the start of a flight. `spin` in revolutions per second, relative to the direction of the flight: x forward roll, y to the
// side, z about the direction of flight. `real`: the kick happens; false when the match tries out what a kick would do.
BallState launch_ball(const Vec3& from, const Vec3& velocity, const Vec3& spin, const BodyContact* contact, bool real, const BallPath& path,
                      const BallConstants& constants, const BallWorld& world);

// The spins a no-spin flight goes through. They look random but follow from the launch and the match clock alone.
void prepare_no_spin(BallState& ball, uint32_t match_frame);

}  // namespace pes::match
