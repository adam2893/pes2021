// The end of a frame for the ball: the line at the ends of the pitch and the net, who holds the ball, the touches, the new path, and what the
// rest of the match is told.
// Ports 0x140424D70, 0x140425E20, 0x140425A90, 0x140872C10 and the areas of the pitch (0x140A72E70).
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md has the numbers and the limits).
// Not ported: which scene or restart places the ball, and the states of a match in which nobody asks for the ball (0x140424D70).
#pragma once

#include <optional>

#include "match/ball_control.h"
#include "match/goal_net.h"

namespace pes::match {

// Where something is on the pitch, as one number of the game with a bit for each fact. The ball counts as outside when it has passed the line
// completely.
enum PitchArea : uint32_t {
  kInside = 1, kOutside = 2, kPastTouchline = 4, kPastGoalLine = 8,
  kNegativeX = 0x10, kPositiveX = 0x20, kPositiveZ = 0x40, kNegativeZ = 0x80,
  kWing = 0x100,               // as far to the side as the penalty area reaches, or farther
  kGoalArea = 0x200,
  kOtherPenaltyArea = 0x400,   // the one at the negative end for side 1
  kPenaltyArea = 0x800,        // the one at the end that `side` points to
  kDeepWing = 0x1000,          // less than 8 m in front of the penalty area, or beside it
  kMiddleWing = 0x2000,        // between there and 12 m from the middle
  kMiddle = 0x4000,
};
uint32_t pitch_area(const PitchMeasures& pitch, float x, float z, int side);
// 1 beside the penalty area, from eight metres before it to the goal line, and less in the `edge` metres round that. 0x140A72FB0 with 12
float wing_share(const PitchMeasures& pitch, const Vec3& place, float edge);
// The same of the penalty area. With 11
float penalty_area_share(const PitchMeasures& pitch, const Vec3& place, float edge);

// What the match is told about the ball, beside its path. Part of the match state (match_state.h): plain values, no padding.
struct BallReport {
  Vec3 last_position, last_velocity;  // before this frame's step
  float heading = 0;                  // of the velocity, degrees
  uint32_t area = 0;                  // PitchArea; 0 when the ball was placed
  // Of the moment when the ball last left the pitch: the frame before, the place 1 cm behind the line, and the place on the line.
  Vec3 out_from, out_at, out_on_line;
  int32_t kicker = kNoPlayer, body_player = kNoPlayer;
  FlightCause cause = FlightCause::None;
  BallKeeper keeper = BallKeeper::Nobody;
  uint8_t body_detail = 0;
  Obstacle hit = Obstacle::None;
  bool touched_body = false, resting = false, moved = false, collided = false, hit_goal = false, kicked = false, special_action = false;
  std::array<bool, 2> at_hips{};      // at_hips() for body_player
  uint8_t unused = 0;
  KickRecord kick;                    // the last one that counted
};
static_assert(sizeof(BallReport) == 2 * 12 + 8 + 3 * 12 + 4 * 4 + 12 + sizeof(KickRecord));

struct BallPlace {
  Vec3 position;
  Quaternion rotation;
};

struct BallFrameSetting {
  const TouchSetting& touch;  // its path is the one of the last frame, as everybody has read it in this frame
  const PitchMeasures& pitch;
  const PitchSituation& situation;
  int8_t surface = 1;                  // of the pitch in this weather
  std::optional<BallPlace> in_hands;   // a player has taken the ball
  std::optional<Vec3> in_scene;        // a scene or the preparation of a restart puts it there
};

// Which side of the goal line the ball is on, judged by the last two frames, and what the net does to it. `path` and `report` as published.
void follow_goal_line(Ball& ball, const BallPath& path, const BallReport& report, const PitchMeasures& pitch, const GoalNet& net, float steps_per_second);

// How the match changes from one part of play to the next, counted by the game (match information +4528). Steps without a name were not needed here.
enum PlayStep : uint8_t { kSceneRunsOut = 1, kBallAtNewPlace = 3, kPlay = 20, kLastPlay = 22 };

// Whether the rest of the frame runs. In most steps between two parts of play it does not: the ball rolls on, and nobody touches it. `scene`: a running
// scene moves the ball; `stopped`: the match stands still. The first step also forgets where the ball would land.
bool rest_of_frame_runs(BallPath& path, uint8_t step, bool scene, bool stopped);

// The rest of the frame. `path` and `report` are the copies that the next frame will read.
void control_ball(Ball& ball, BallPath& path, BallReport& report, const BallFrameSetting& setting);

// The last part of it.
void report_ball(Ball& ball, BallPath& path, BallReport& report, const BallFrameSetting& setting);

}  // namespace pes::match
