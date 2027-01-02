// What a man keeps while he waits to react (wait_to_react.h). Part of the match state: plain values, no padding.
#pragma once

#include <cstdint>

#include "math/vector.h"

namespace pes::match {

struct WaitMemory {
  enum class Phase : int32_t { fresh = 0, stands = 1, goes_on = 2, looks_round = 3 };
  Phase phase = Phase::fresh;
  Vec3 began;                                // where he was then
  int32_t action = 2, pace = 0;              // with which he goes on
  float way = 0;                             // in which he goes on, degrees
  Vec3 look;
  int32_t frames = 0;
  float facing = 0;                          // at the beginning, or when he lost the ball (kept as the original does; nobody asks for it)
  float stepped = 0;                         // the way of his step then
  int32_t keeps_eyes = false;                // WaitSight::keeps_eyes then
  int32_t slows_in = 0;                      // frames
};

}  // namespace pes::match
