// The whole of a player goes up or down over the pitch while a movement plays: his hands come to a ball that is higher or lower than the movement has them.
// Source: PES2021.exe 1.01.00, 0x141EB3830 (begins), 0x141EB3AF0, 0x141EB2450 and 0x141EB3360 (a frame of it); 0x141EB2540 makes it curved.
// fidelity: exact against running frames of the original with made-up lifts, except `curved` (static reading)
#pragma once

#include <cstdint>

namespace pes::match {

// To `height` metres in the frames from `from` until before `top`, back from there to `until`. The first frame is 1. However high he then is: from `until` on he is on the
// ground again.
struct LiftOrder {
  float height = 0;
  int32_t from = 0, until = 0, top = 0;
  bool curved = false;   // fast at the ends and slow at the top, and measured from the pitch; else even steps from where he is
};

struct BodyLift {
  float height = 0, up = 0, down = 0;   // the last two: metres a frame
  int32_t from = 0, until = 0, top = 0, curved = false;
  int32_t frame = 0;                    // 0: none goes on

  static BodyLift begin(const LiftOrder& order);
  float next(float height_now);         // his height after one more frame; without a lift he stands on the ground
};

}  // namespace pes::match
