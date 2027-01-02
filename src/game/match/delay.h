// A man stays between the opponent with the ball and the own goal and holds him up: where he stands, by which way he gets there, how fast, and where he looks.
// Source: PES2021.exe 1.01.00, the behaviour "delay" (work 51, method table 0x142634B38): its frame 0x140964390, the place 0x14096A4F0 with the line 0x140697560, the way 0x140965CE0, the manner
// 0x1409677C0 with 0x140966400 (whether he may stay as he is), the look 0x140964DB0 and the style 0x140965AB0. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (delay_live.py).
#pragma once

#include <array>
#include <cstdint>

#include "match/closer_sight.h"

namespace pes::match {

// What he keeps while it is his work. Part of the match state: plain values, no padding.
struct DelayMemory {
  int32_t frames = 0;                        // in this work
  int32_t whom = kNobodyInShape;
  float first_x = 0;                         // where that one was when he took him on
  float side = 0;                            // ClosingIn::beside
  int32_t in_line = false;                   // he is between the ball and the goal
  int32_t rushes = false;                    // at the beginning: he sprints at a ball that he can reach in time
  float rush_room = 0;                       // metres
  float line_way = 0;                        // of the line that he stands on, from the ball to the goal; of the last frame. Starts as it was when he did this work last
};
static_assert(sizeof(DelayMemory) == 32);

// One frame of it. `memory`: as new, but for line_way, when he had another work in the frame before.
CloserOrder delay(const CloserSight& sight, int man, DelayMemory& memory);
// The place between the ball and the own goal, so many metres from the ball, where he would stand against that one. 0x140697560
Vec3 place_on_line(const CloserSight& sight, int man, int32_t whom, float metres);

}  // namespace pes::match
