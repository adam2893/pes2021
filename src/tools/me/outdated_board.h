// What the match keeps of the distances while a check runs, measured a little beside where the ball and the players are now: a rule that reads the wrong one then shows. The original's side of it is
// outdated_board.py, with the same places.
#pragma once

#include "match/match_board.h"

inline void outdated(pes::match::KeptDistances& kept, pes::match::Places places, pes::match::Vec3 ball, float line) {
  ball.x += 0.625f, ball.z += -0.4375f;
  kept.measure_ball(places, ball, line);
  for (auto& place : places) if (place) place->x += -0.375f, place->z += 0.3125f;
  for (size_t goal = 0; goal < 2; ++goal) kept.measure_goal(places, goal, line);
}

// Once the board's players and the ball's path are there. Somebody who does not play stands at z 1000, unless it is told who plays.
inline void outdated(pes::match::MatchBoard& board, std::optional<std::array<bool, 22>> plays = {}) {
  pes::match::Places places;
  for (size_t p = 0; p < places.size(); ++p) if (plays ? (*plays)[p] : board.players[p].place.z < 1000.0f) places[p] = board.players[p].place;
  outdated(board.kept, places, board.ball.point(0).position, board.pitch.goal.line);
}
