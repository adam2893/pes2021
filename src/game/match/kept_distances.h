// How far the players are from the ball and which way they lie from it and from the two goals. The match does not measure this in every frame, and whoever decides or moves goes by what it has kept:
// the goals every fourth frame, one after the other; the ball every fifth frame while somebody has it, and the more often the faster it is while nobody has.
// Source: PES2021.exe 1.01.00, 0x140457070 with 0x14045B420 (goals) and 0x14045B090 (ball); read directly, or by 0x140439F50, 0x14044E0D0 and 0x1404C8E60 (he and the ball), 0x140A71260, 0x140439F90, 0x140A714A0, 0x140A714E0 and 0x1404C8E00 (he and the goal that he attacks),
// 0x140A71440, 0x140587E20, 0x140A714C0, 0x14057D930, 0x140587E70 and 0x140A71500 (he and his own goal), 0x140A71220, 0x140A71240, 0x140A71460 and 0x140A71480 (the ball and the two goals).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>

#include "match/pitch_math.h"

namespace pes::match {

using Places = std::array<std::optional<Vec3>, 22>;   // of the players who are on the pitch

struct KeptDistances {
  static constexpr float kNowhere = 1000000.0f;
  struct Goal {
    std::array<float, 22> squared{}, along{};         // of his distance from its middle, and how far he is from its line; kNowhere for somebody who is not on the pitch
    std::array<float, 22> from{};                     // direction from its middle to him
    float ball_squared = 0, ball_way = 0;             // of the ball's distance from its middle, and the direction from the ball to it; measured together with the ball
  };
  std::array<float, 22> squared{};                    // of his distance from the ball; kNowhere for somebody who is not on the pitch
  std::array<float, 22> from_ball{};                  // direction from the ball to him
  std::array<Goal, 2> goals{};                        // first the goal at -x
  int32_t known = false;                              // it has been measured since the players were placed

  int32_t nearest(bool second) const { return static_cast<int32_t>(std::min_element(squared.begin() + 11 * second, squared.begin() + 11 + 11 * second) - squared.begin()); }   // to the ball, of a team
  float metres(int32_t player) const { return std::sqrt(squared[static_cast<size_t>(player)]); }
  float to_ball(int32_t player) const { return math::wrapped_degrees(from_ball[static_cast<size_t>(player)] + 180.0f); }
  const Goal& goal(float side) const { return goals[side > 0.0f]; }   // `side`: 1 or -1, the goal's
  float goal_squared(int32_t player, float side) const { return goal(side).squared[static_cast<size_t>(player)]; }
  float from_goal(int32_t player, float side) const { return goal(side).from[static_cast<size_t>(player)]; }
  float to_goal(int32_t player, float side) const { return math::wrapped_degrees(from_goal(player, side) + 180.0f); }

  void measure_ball(const Places& places, const Vec3& ball, float line);
  void measure_goal(const Places& places, size_t goal, float line);
};
static_assert(sizeof(KeptDistances) == 181 * sizeof(int32_t));

struct MatchState;
struct MoveMatch;
// At the start of a frame: the goal whose turn it is. Where nothing is known yet, everything.
void keep_goal_ways(MatchState& state, const MoveMatch& match);
// And, once it is known who has the ball, the ball when it is due. Whether it was.
bool keep_ball_distances(MatchState& state, const MoveMatch& match);

}  // namespace pes::match
