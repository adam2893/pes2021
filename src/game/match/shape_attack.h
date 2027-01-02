// The shape of a team with the ball. See shape_attack.cpp and shape_attack_men.cpp.
#pragma once

#include "match/team_shape.h"

namespace pes::match {

// The whole of it, 0x14067B640, for a match that runs. Not there: the men who offer themselves for a pass (0x1405DB800, its last step in play),
// and who stays where he was for a moment after a corner (0x14067C4B0).
void place_attack(const ShapeSight& sight, const RowLists& lists, TeamShape& shape, ShapePlaces& places);

// The steps of it, in the original's order.
void choose_staying_back(const ShapeSight& sight, TeamShape& shape);                                 // 0x140681A20
void stretch_attack(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);           // 0x140680980
void shift_to_ball_side(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);       // 0x14067BC10
void widen_attack(const ShapeSight& sight, const RowLists& lists, ShapePlaces& places);              // 0x14067D6D0
void step_up_for_passer(const ShapeSight& sight, ShapePlaces& places);                               // 0x14067D4A0
void pull_towards_rows(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);        // 0x14067B470, 0x14067C050
void send_full_backs(const ShapeSight& sight, const RowLists& lists, TeamShape& shape, ShapePlaces& places);   // 0x14067EC20, 0x14067ECC0
void spread_build_up(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);          // 0x1405F3840 in play: the back row while the ball is near it
void drop_spare_man(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);           // 0x1406805A0: between the centre backs
void leave_side_to_full_backs(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);   // 0x14067B540, instruction 4
void gather_at_target(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);         // 0x14067C130
void push_up(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);                  // 0x14067E450: seven men while the team needs goals
void spread_last_men(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);          // 0x14067E6C0: and those who stay behind them

// Who stands within ten metres ahead or behind of a place on the pitch and on the same side makes room: up to eight metres to the side. 0x14067B250
void make_room(const ShapeSight& sight, ShapePlaces& places, int man, float x, float z);

}  // namespace pes::match
