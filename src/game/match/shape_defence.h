// The shape of a team without the ball. See shape_defence.cpp.
#pragma once

#include <optional>

#include "match/shape_duties.h"
#include "match/team_shape.h"

namespace pes::match {

// The whole of it, 0x140681FF0. The roles of `sight` become those of the duties; what it gives back are the men of each row.
RowLists place_defence(ShapeSight& sight, DefendingRows& rows, TeamShape& shape, ShapePlaces& places);

// While defenders are still up the pitch, the others form the back row alone. Nothing when none is missing. 0x140687A80
struct LateDefenders {
  RowList row;
  uint32_t men = 0;                                         // a bit for each in `row`
};
std::optional<LateDefenders> without_late_defenders(const ShapeSight& sight, int defenders);

// The steps of it, in the original's order. They read the roles of `sight`, which are those of the duties by then.
RowLists lists_by_duty(const ShapeSight& sight, const DefendingRows& rows, TeamShape& shape);                  // 0x140682320
void set_row_width(const ShapeSight& sight, ShapeRow row, int defenders, RowList& list);                       // 0x140688300; `defenders`: in the back row
void mirror(RowList& row);                                                                                     // 0x140640C80
void place_men_in_rows(const ShapeSight& sight, const RowLists& lists, TeamShape& shape, ShapePlaces& places);   // 0x140682770
void trade_places(const ShapeSight& sight, const RowLists& lists, ShapePlaces& places);                          // 0x140685800
void close_gaps(const ShapeSight& sight, const DefendingRows& rows, const RowLists& lists, const TeamShape& shape, ShapePlaces& places);   // 0x140686190
void stagger_midfield(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);                   // 0x1406847C0: on the side away from the ball between two defenders
void cover_neighbours(const ShapeSight& sight, const DefendingRows& rows, int defenders, ShapePlaces& places);   // 0x140683DB0
void hold_outer_midfielders(const ShapeSight& sight, const RowLists& lists, const TeamShape& shape, ShapePlaces& places);      // 0x140684390
void place_wide_men(const ShapeSight& sight, const DefendingRows& rows, const TeamShape& shape, ShapePlaces& places);          // 0x140685D70, instruction 16
void draw_midfield_to_ball(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);              // 0x140685270
void press_at_side(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);                      // 0x140682540
void line_up_outermost(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);                  // 0x1406853F0: away from the ball, midfielder before defender
void send_named_forwards(const ShapeSight& sight, const TeamShape& shape, ShapePlaces& places);                // 0x1406850E0, instruction 15

}  // namespace pes::match
