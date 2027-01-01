// The shape a team keeps and carries on from frame to frame. See shape_team.cpp.
#pragma once

#include <array>
#include <cstdint>

#include "match/shape_duties.h"
#include "match/shape_turnover.h"
#include "match/team_shape.h"

namespace pes::match {

struct ShapeMemory {
  TeamShape shape;
  DefendingRows duties;
  Turnover turnover;
  std::array<ShapePlaces, 2> of_phase{};   // where the men belonged the last time that the team worked out its shape without the ball and with it (+15796, +15532)
};

// One frame of it, while the match runs and after follow_turnover(). `mixes`: as there; `frame`: the number of the frame. Sets the phase, the roles and the followed
// ball of the sight; sight.before has to be a copy of the shape as it was at the beginning of the frame. The result is memory.shape.places. 0x1404F9DC0
void run_team_shape(ShapeSight& sight, bool mixes, int32_t frame, ShapeMemory& memory);

void shape_one_phase(ShapeSight& sight, Phase phase, ShapeMemory& memory);      // 0x14051D9E0 in play
void tell_places(const ShapeSight& sight, TeamShape& shape);                    // 0x140A408C0 in play, once a restart has faded

}  // namespace pes::match
