// When a player has recovered from a stagger or a fall and may do something else.
// Source: PES2021.exe 1.01.00, 0x14072DD90 (stagger) and 0x14072DBD0 (fall).
#pragma once

#include <array>
#include <cstdint>

#include "anim/animation_data.h"
#include "match/pitch_math.h"

namespace pes::match {

struct Recovery {
  bool falls = false;
  int32_t clip = -1, frame = 0;
  bool by_player = false;          // not by the ball
  int32_t place = 0;               // Blow::place at the beginning
  bool play_stopped = false;       // play is not running or the ball is out (the second one probable)
  float pushed_depth = 0;          // how deep another player who pushes him now is in him, metres
  Vec3 at, target, ball_soon;      // his place, where he is to go, and the ball in frames_of(10) frames
  float facing = 0;                // degrees
  float way_from_ball = 0;         // direction from the ball to him, degrees
  bool other_owns_ball = false;
  int32_t recovery = 40;           // ability 41, as it is now
  int32_t work = 0;                // PlayerData + 1488
  bool near_ground = false;        // mark 2
  std::array<float, 2> knees{};    // heights of his joints 2 and 5, metres
  float size = 1;                  // of his body
};

bool may_leave_stagger(const Recovery& r, const anim::MotionInfo& info, float rate);
bool may_leave_fall(const Recovery& r, const anim::MotionInfo& info, float rate);

// Whether another action (its number) that he is asked for may take over before that. gets_up: PlayerAction::stagger.step is 2. 0x14072E450 (stagger), 0x14072E360 (fall)
struct OffFeet {
  bool falls = false, gets_up = false;
  int32_t clip = -1, frame = 0;
};
bool gives_way_to(const OffFeet& now, int32_t action, const anim::MotionInfo& info, float rate);

}  // namespace pes::match
