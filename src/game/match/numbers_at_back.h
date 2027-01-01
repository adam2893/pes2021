// Whether a team without the ball is outnumbered between the ball and its own goal. Its men go at the one with the ball more carefully then (first_defender.h).
// Source: PES2021.exe 1.01.00, 0x14045C230; once a frame, after both teams have thought and before it is worked out who plays the ball next. The names are probable.
// fidelity: exact against the original function in a recorded match, also with the situation changed at random (numbers_at_back_live.py).
#pragma once

#include <array>
#include <cstdint>

#include "math/vector.h"

namespace pes::match {

// Part of the match state: plain values, no padding.
struct NumbersAtBack {
  // Who has been counted once counts for a second: as an attacker, as a defender.
  std::array<std::array<int8_t, 2>, 22> counts_on{};
  std::array<int32_t, 2> outnumbered{};      // each side: fewer of its men are there than of the others
};

struct NumbersSight {
  struct Man {
    math::Vec3 place;
    bool on_pitch = false;
    bool gets_pass = false;                  // his work is to get the ball that comes to him (5)
    int32_t follower = 255;                  // the opponent who looks after him, 0 to 21
  };
  std::array<Man, 22> men;
  std::array<int32_t, 2> up{1, -1};
  std::array<int32_t, 2> attack_level{};     // ShapeSight::attack_level
  std::array<int32_t, 2> goalkeeper{0, 0};   // his number in his team
  math::Vec3 ball;                           // where everybody expects it
  int32_t toucher = 255;                     // ShapeSight::toucher, 0 to 21
  float goal_line = 0, penalty_area_half_width = 0;
  float rate = 0;
};

void count_at_back(const NumbersSight& sight, NumbersAtBack& memory);

}  // namespace pes::match
