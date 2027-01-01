// A push of the second stick alone with the ball at his feet: he is to take the ball that way with a movement of the table, also one that slides it aside, and turned
// to the goal. The order stays until he has begun such a movement or something else comes up, whatever the sticks do meanwhile.
// Source: PES2021.exe 1.01.00, 0x1409323D0 and 0x1409F4DB0 for an order of action 5; the message says it with bit 25 of its second word.
#pragma once

#include <cstdint>
#include <type_traits>

namespace pes::match {

struct FlickOrder {
  int32_t waits = false;
  int32_t since = 0;         // match frame in which it came
  float way = 0;             // follows the stick while that stays on about the same side
  float other_way = -1.0f;   // nearly the opposite, until the stick has pointed there a second time; below 0: none
  int32_t slides = true, more_ways = false;   // TableOrder
};
static_assert(std::is_trivially_copyable_v<FlickOrder> && sizeof(FlickOrder) == 6 * sizeof(int32_t));

// What the order's end depends on.
struct FlickMoment {
  int32_t frame = 0;         // of the match
  float rate = 0;
  bool side_has_ball = false;
  bool leaves_it = false;    // somebody else of his side is nearer to the ball, and he does not have it
  // The last touch of the ball.
  int32_t touched = 0, touch_kind = 0;
  bool own_touch = false;
  float squared_from_touch = 0;   // of the distance from where it was
  // What he does.
  int32_t action = 0;
  bool action_begins = false, looks_for_trap = false;   // the latter: a trap in TrapStep::may_look_again or ::after_bad_touch
  int32_t clip_frame = 0, clip_touch = 0;   // match frames; the first touch, 0: none
  bool by_table = false;
  int32_t table_since = 0;   // match frame in which the present row began,
  bool table_holds = false, table_keeps_row = false, across = false;   // TableDribbleMemory::holds_on, ::keeps_row, ::shown_as is 5
  // What he is asked to do in this frame, without the order: MoveOrder::kind, PlayerOrder::action, whether he is to go anywhere, and whether it is a skill move or a kick.
  int32_t kind = 0, asked = 0;
  bool goes = false, tricks = false, kicks = false;
};

// Whether the order is over. It may become one that allows more_ways.
bool flick_order_ends(FlickOrder& order, const FlickMoment& now);

// The stick while the order waits: `way` in degrees, `goes`: it is pushed. `traps`: he takes the ball.
void turn_flick(FlickOrder& order, float way, bool goes, bool traps);

}  // namespace pes::match
