// Groups of the kinds of actions, which rules of all sorts ask for.
// Source: PES2021.exe 1.01.00, the table 0x1426484F0 with its readers 0x140A6E150, 0x140A6E340, 0x140A6E320, 0x140A6E450, 0x140A6E3F0 and 0x140A6E050; 0x140A6E220 and 0x140A6E470.
#pragma once

#include <cstdint>

namespace pes::match {

inline constexpr int32_t kGetsReady = 71;  // a goalkeeper, for a shot (player_frame_ready.cpp)

constexpr bool lies_or_falls(int32_t action) { return action == 17 || action == 80 || action == 82 || action == 87; }   // the name is probable
constexpr bool runs_with_ball(int32_t action) { return action >= 4 && action <= 6; }
constexpr bool kicks_in_play(int32_t action) { return action >= 8 && action <= 10; }
constexpr bool restarts(int32_t action) { return action >= 30 && action <= 39; }          // 0x140A6E200; the name is a guess
constexpr bool saves(int32_t action) { return action >= 56 && action <= 61; }
constexpr bool saves_or_picks_up(int32_t action) { return saves(action) || action == 69; }
// Also the kicks and throws of a restart, and what goalkeepers do to send the ball away.
constexpr bool sends_ball(int32_t action) {
  return kicks_in_play(action) || action == 25 || action == 27 || action == 28 || (action >= 31 && action <= 33) || (action >= 36 && action <= 39) || (action >= 41 && action <= 43) ||
         action == 50 || action == 51 || action == 54 || saves(action) || (action >= 63 && action <= 66) || action == 68;
}
// All that have to do with the ball.
constexpr bool at_the_ball(int32_t action) { return (action >= 4 && action <= 14) || action == 35 || action == 69 || sends_ball(action); }
// Those of the others that can play the ball: only they have a touch that anybody looks at.
constexpr bool has_touch(int32_t action) { return action != 0 && action != 2 && action != 3; }
// He goes with his eyes on something else than his way. 0x140A6E540
constexpr bool watches(int32_t action) { return action == 3 || action == 5 || action == 6; }
// He stands on his feet, with the ball or without.
constexpr bool on_his_feet(int32_t a) {
  return a == 0 || (a >= 2 && a <= 7) || a == 16 || a == 18 || (a >= 20 && a <= 24) || a == 26 || a == 30 || a == 34 || a == 40 || (a >= 44 && a <= 49) || a == 52 || a == 53 || a == 55 || a == 62 || a == 67 ||
         a == 70 || a == 71 || a == 73 || a == 74 || (a >= 87 && a <= 89) || a == 91;
}
// He has the ball at a restart, or waits for one (meaning probable). 0x140A6E470
constexpr bool waits_at_restart(int32_t a) { return (a >= 22 && a <= 24) || a == 26 || a == 30 || a == 34 || a == 44 || a == 49 || a == 52 || a == 53 || a == 62; }
// Movements of a save without a touch that he may still leave.
constexpr bool leaves_untouched(int32_t clip) {
  return (clip >= 1887 && clip <= 1891) || clip == 1897 || clip == 1898 || clip == 1901 || (clip >= 1905 && clip <= 1933) || clip == 4212 || clip == 4357 || clip == 4358;
}

}  // namespace pes::match
