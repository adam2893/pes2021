// What the match keeps of the thinking of both teams from frame to frame (team_play.h). Part of the match state: plain values, no padding.
#pragma once

#include <array>
#include <cstdint>

#include "match/player_move.h"
#include "match/shape_team.h"
#include "match/way_plan.h"

namespace pes::match {

// Of an outfield player who decides for himself.
struct ManPlay {
  int32_t decides = false;                   // he did in the last frame; the rest counts only then
  WayPlan way;                               // the way he is on,
  Vec3 stops;                                // and stop_offset() when he last decided
  MoveOrder move;                            // his last order,
  int32_t action = 2;                        // and the kind of action he was asked for
  int32_t joined = false;                    // WalkOrder::joins
};

struct TeamPlay {
  static constexpr int32_t kOwnBall = 5;     // the zone while the team itself has the ball, or nothing is known yet
  static constexpr int32_t kLongAgo = -100000;
  ShapeMemory formed;                        // its shape as it has worked it out last; its men go by that
  int32_t has_ball = false;                  // as it knew it then
  int32_t ball_zone = kOwnBall;              // ShapeSight::ball_zone
  int32_t won_at = kLongAgo;                 // the match frame in which it won the ball last
  std::array<ManPlay, kShapeMen> men;
};
static_assert(sizeof(ManPlay) == 3 * sizeof(int32_t) + sizeof(WayPlan) + sizeof(Vec3) + sizeof(MoveOrder));
static_assert(sizeof(ShapeMemory) == sizeof(TeamShape) + sizeof(DefendingRows) + sizeof(Turnover) + 2 * sizeof(ShapePlaces));
static_assert(sizeof(TeamShape) == 5 * sizeof(ShapePlaces) + 4 * kShapeMen * sizeof(int32_t) + 6 * (4 * sizeof(float) + sizeof(int32_t)) + 2 * kShapeMen * 2 * sizeof(int32_t) + 7 * sizeof(float) + 6 * sizeof(int32_t));
static_assert(sizeof(Turnover) == 2 * kShapeMen * sizeof(float) + 2 * sizeof(int32_t));
static_assert(sizeof(TeamPlay) == sizeof(ShapeMemory) + 3 * sizeof(int32_t) + kShapeMen * sizeof(ManPlay));

}  // namespace pes::match
