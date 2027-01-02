// The whole shape of a team in one frame, and who is sent where by name. See shape_frame.cpp.
#pragma once

#include "match/shape_duties.h"
#include "match/team_shape.h"

namespace pes::match {

// From the formation to the places of this frame: reads `formation`, writes `moved`, both of play or of the restart as the sight says. The roles of `sight` become
// those of the duties. Only where can_place_block() allows it. 0x1405EC600
void place_team(ShapeSight& sight, DefendingRows& rows, TeamShape& shape);

Vec3 keeper_place(const ShapeSight& sight);                            // on the pitch, while the ball is in play. 0x1405EC1D0
void choose_sent_forward(const ShapeSight& sight, TeamShape& shape);   // the defender with the highest header, while the team needs goals. 0x1405FC860
void choose_best_target(const ShapeSight& sight, TeamShape& shape);    // the best header among the forwards. 0x1405FC500

}  // namespace pes::match
