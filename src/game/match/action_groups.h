// Groups of the kinds of actions, which rules of all sorts ask for.
// Source: PES2021.exe 1.01.00, the table 0x1426484F0 with its readers 0x140A6E150, 0x140A6E340, 0x140A6E320, 0x140A6E450 and 0x140A6E050.
#pragma once

#include <cstdint>

namespace pes::match {

constexpr bool runs_with_ball(int32_t action) { return action >= 4 && action <= 6; }
constexpr bool kicks_in_play(int32_t action) { return action >= 8 && action <= 10; }
constexpr bool saves_or_picks_up(int32_t action) { return (action >= 56 && action <= 61) || action == 69; }
// Also the kicks and throws of a restart, and what goalkeepers do to send the ball away.
constexpr bool sends_ball(int32_t action) {
  return kicks_in_play(action) || action == 25 || action == 27 || action == 28 || (action >= 31 && action <= 33) || (action >= 36 && action <= 39) || (action >= 41 && action <= 43) ||
         action == 50 || action == 51 || action == 54 || (action >= 56 && action <= 61) || (action >= 63 && action <= 66) || action == 68;
}
// All that have to do with the ball.
constexpr bool at_the_ball(int32_t action) { return (action >= 4 && action <= 14) || action == 35 || action == 69 || sends_ball(action); }

}  // namespace pes::match
