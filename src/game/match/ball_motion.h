// The ball between two contacts with players: flight, bounce, roll and rest, one fixed step at a time.
// Ports the integrator (0x140876360), its air forces (0x140874470) and the simulation loop (0x140873EE0). The game runs the loop once per
// kick for 250 steps and plays the result back, one step per frame (0x140870E90, 0x14086D570).
// fidelity: exact against the original functions run in the emulation oracle, on the recorded states (bit for bit, rotation included;
// tests/game/ball_motion_replay_test.cpp), and against the steps between recorded frames of real matches
// (src/tools/me/ball_capture_check.cpp; docs/me/findings.md has the numbers and the limits).
// The path that is prepared at a kick and played back: ball_path.h. Not ported: what sets the launch speed and spin, contact with players,
// posts and net.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

#include "match/ball_constants.h"
#include "math/vector.h"

namespace pes::match {

using math::Quaternion;
using math::Vec3;

inline constexpr float kBallRadius = 0.10868593f;
// A solid ball of 0.43 kg. The game keeps angular momentum, not spin: momentum = inertia * spin (kg m^2 / s, rad/s).
inline constexpr float kBallInertia = 0.4f * 0.43f * kBallRadius * kBallRadius;
inline constexpr float kBallInverseInertia = 1.0f / kBallInertia;

// Part of the match state (match_state.h): plain values, no padding.
struct BallState {
  Vec3 position, velocity, angular_momentum;
  float launch_direction = 0;  // degrees; set at a kick, not used by the flight
  // No-spin flight (the game's "nonSpin"): the sideways force follows a fixed list of spins (kept as angular momentum), one per 0.4 s,
  // instead of the real spin. The first bounce ends it.
  float no_spin_time = 0;
  std::array<Vec3, 6> no_spin_sequence{};
  bool no_spin = false;
  uint8_t no_spin_kind = 3;  // how the list was made at the kick (0, 1, 2); 3 without one
  int16_t surface = 1;       // 0..5; any other value counts as 1, as in the game
  Quaternion rotation;
};

struct BallStepOptions {
  bool simplified = false;       // no spin force and no spin effects at a bounce
  bool update_rotation = true;
  bool launch_step = false;      // first step after a kick: keep the launch velocity unless the ball would touch the ground
  bool raised_pitch = false;     // match mode 10: the ground outside 60 m x 39.7 m lies 2.55 m lower
};

// Advances the ball by dt seconds. dt may be negative (the game also runs the ball backwards).
void step_ball(BallState& ball, const BallConstants& constants, float dt, const BallStepOptions& options = {});

// The state after each of `steps` steps of 1 / steps_per_second. `launched` marks the first step as a launch step.
std::vector<BallState> simulate_ball(BallState ball, const BallConstants& constants, float steps_per_second, bool launched, int steps,
                                     bool raised_pitch = false);

// The ball as the rest of the match sees it in one frame of the playback.
struct BallSeen {
  Vec3 position, velocity;
  Quaternion rotation;
};
Quaternion normalised(const Quaternion& q);
// `before` is the position one step earlier. The velocity is the way covered, not the velocity of the simulation: the two differ at a bounce.
BallSeen see_ball(const Vec3& before, const BallState& point, float steps_per_second);

}  // namespace pes::match
