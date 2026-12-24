// The ball's prepared path. At a kick the game runs the ball 250 steps ahead and notes where it peaks, lands and slows down; every frame it
// moves along that path and computes one more point at the far end. Players, goalkeepers and referee read the path, not the simulation.
// Ports the whole run (0x140876020), one more point (0x140876200), the observers of both (Match::BallInfoUpdate...) and the step of a frame
// (0x140870E90).
// fidelity: exact against the original functions run in the emulation oracle (src/tools/me/port_check.py, tests/game/match_port_test.cpp;
// numbers in docs/me/slice-a.md).
#pragma once
#include <array>
#include <cstdint>

#include "match/ball_motion.h"

namespace pes::match {

inline constexpr uint8_t kNoPlayer = 0xFF;

struct BallPoint {
  Vec3 position;
  Quaternion rotation;
  Vec3 angular_momentum;
};

// Up to three places where the ball comes down. A height below 0 marks an empty entry.
struct Landings {
  static constexpr Vec3 kNone{0.0f, -1.0f, 0.0f};
  std::array<Vec3, 3> position{kNone, kNone, kNone};
  std::array<int32_t, 3> frames{};  // until the ball is there, counted down to 0

  void count_down();
};

// What a kick record says beyond the ball: the match passes it on to everybody who reads the path.
struct KickNote {
  Vec3 aim;                             // the record's target; 0 when several players kicked
  Vec3 second;                          // meaning not established
  std::array<uint32_t, 4> attached{};   // meaning not established
};

// Part of the match state (match_state.h): plain values, no padding.
struct BallPath {
  static constexpr int kPoints = 250;
  KickNote note;                // of the kick this path began with

  Vec3 peak = Landings::kNone;  // of the present flight; after a bounce that of the next one, if it reaches 0.5 m
  float peak_height = 0;        // of the first flight
  Vec3 slow_place;              // where the ball first rolls or flies slower than 25 km/h; stays the old one when it does not
  Landings drops;               // landings from the moment the ball has been 1 m high
  Landings bounces;             // all landings
  bool drop_on_pitch = false;
  bool bounced = false;         // since the kick
  uint16_t slow_frames = 0;     // frames since the kick below 1 km/h
  uint16_t frames = 0;          // since the kick
  uint8_t holder = kNoPlayer;    // the player who has the ball in the hands or otherwise fixed to the body
  int8_t surface = 1;           // of the pitch
  std::array<BallPoint, kPoints> points{};
  Vec3 velocity;                // of the ball in this frame, metres per second

  // Point i, or the last one for a larger i.
  const BallPoint& point(int i) const { return points[static_cast<size_t>(i < kPoints ? i : kPoints - 1)]; }
  // The way of the step that leads to point i, in metres; for i = 0 the one the ball has just made.
  Vec3 step(int i, float steps_per_second) const {
    if (i != 0) return point(i).position - point(i - 1).position;
    return {velocity.x / steps_per_second, velocity.y / steps_per_second, velocity.z / steps_per_second};
  }
};
static_assert(sizeof(BallPath) == 40 + 12 + 4 + 12 + 2 * 48 + 8 + BallPath::kPoints * 40 + 12);

// What the ball's motion takes from the match.
struct BallWorld {
  float steps_per_second = 60;
  bool raised_pitch = false;  // match mode 10, see BallStepOptions
};

enum class FlightCause : int32_t { None = 0, Kick = 1, SharedKick = 2, Placed = 3 };

// Part of the match state (match_state.h): plain values, no padding.
struct Ball {
  Vec3 last_position, last_velocity;  // before this frame's step
  BallState now;
  BallState path_end;  // the state after the last prepared point
  float phase = 0;     // progress between two points of the path, 0 to 1; stays 0 while the match runs at normal speed
  float spin_rate = 0;  // revolutions per second

  Vec3 goal_contact = Landings::kNone;  // where the ball met a post, the bar or the net in this frame; a height below 0: nowhere
  KickNote note;
  FlightCause cause = FlightCause::None;
  int32_t last_player = kNoPlayer;       // who touched the ball last
  int32_t kicker = kNoPlayer;            // who began the present flight
  int32_t contested_by = kNoPlayer;      // whose contested touch began it, and with which action
  uint8_t contested_action = 0;
  bool resting = false;                  // the path stays where the ball is
  bool special_action = false;           // action 18 in variant 22 or 23; meaning not established
  bool touched = false;                  // by a player since the match began
  // Of this frame.
  bool new_path = false, moved = false, shared_kick = false, kicked = false;
};
static_assert(sizeof(BallState) == 3 * 12 + 2 * 4 + 6 * 12 + 4 + 16);
static_assert(sizeof(Ball) == 2 * 12 + 2 * sizeof(BallState) + 2 * 4 + 12 + 40 + 4 * 4 + 8);

// Runs `ball` ahead and fills the path. `ball` becomes the state at the last point.
void predict_path(BallState& ball, BallPath& path, const BallConstants& constants, const BallWorld& world);

// Drops the first point of the path and computes one more after `end`, the state at the last point.
void extend_path(BallState& end, BallPath& path, const BallConstants& constants, const BallWorld& world);

// One frame: moves the ball `step` points along its path (1 at normal speed). `controlled`: a player has the ball, so its landings no longer
// matter.
void advance_ball(Ball& ball, BallPath& path, const BallConstants& constants, const BallWorld& world, float step, bool controlled,
                  uint8_t holder);

}  // namespace pes::match
