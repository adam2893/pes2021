#include "match/kept_distances.h"

#include "match/match_state.h"
#include "match/player_move.h"

namespace pes::match {
namespace {
constexpr int32_t kLongest = 4;   // frames without a look at the ball

Vec3 middle(size_t goal, float line) { return {goal == 0 ? -line : line, 0.0f, 0.0f}; }

Places places_of(const MatchState& state) {
  Places places;
  for (size_t p = 0; p < places.size(); ++p)
    if (state.bodies[p].now.clip >= 0) places[p] = state.motion[p].position;
  return places;
}
}  // namespace

void KeptDistances::measure_ball(const Places& places, const Vec3& ball, float line) {
  for (size_t goal = 0; goal < 2; ++goal) goals[goal].ball_squared = level_squared(ball, middle(goal, line)), goals[goal].ball_way = direction(ball, middle(goal, line));
  for (size_t p = 0; p < places.size(); ++p) squared[p] = places[p] ? level_squared(ball, *places[p]) : kNowhere, from_ball[p] = places[p] ? direction(ball, *places[p]) : 0.0f;
}

void KeptDistances::measure_goal(const Places& places, size_t goal, float line) {
  const Vec3 at = middle(goal, line);
  Goal& kept = goals[goal];
  for (size_t p = 0; p < places.size(); ++p) {
    const std::optional<Vec3>& place = places[p];
    kept.squared[p] = place ? level_squared(at, *place) : kNowhere, kept.along[p] = place ? std::fabs(at.x - place->x) : kNowhere, kept.from[p] = place ? direction(at, *place) : 0.0f;
  }
}

void keep_goal_ways(MatchState& state, const MoveMatch& match) {
  KeptDistances& kept = state.distances;
  const bool all = kept.known == 0;
  const Places places = places_of(state);
  for (size_t goal = 0; goal < 2; ++goal)
    if (all || static_cast<size_t>(match.frame & 3) == goal) kept.measure_goal(places, goal, match.pitch.goal.line);
  if (!all) return;
  kept.measure_ball(places, state.ball_path.published.point(0).position, match.pitch.goal.line);
  kept.known = true, state.next_play.waited = kLongest;   // so the ball and the times of arrival are due as well
}

bool keep_ball_distances(MatchState& state, const MoveMatch& match) {
  const BallPath& ball = state.ball_path.published;
  const int32_t most = is_player(state.control.owner) ? kLongest : kLongest - static_cast<int32_t>(math::length(ball.velocity) * 3.6f) / 15;
  if (++state.next_play.waited <= most) return false;
  state.next_play.waited = 0;
  state.distances.measure_ball(places_of(state), ball.point(0).position, match.pitch.goal.line);
  return true;
}

}  // namespace pes::match
