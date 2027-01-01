// The random numbers of kicks. Every player has a generator of his own, part of the match state.
// Ports channel 2 of the game's four-channel generator: Random_LcgSet_Draw (0x140A92470), the player's draw below a limit (0x1406E6BF0) and the
// bell curve (0x140A92590). Channel 1, which decisions use, counts in the same way. The start value comes from the match setup.
// fidelity: exact against the original functions run in the emulation oracle (docs/me/slice-a.md).
#pragma once

#include <cstdint>

namespace pes::match {

struct MatchRandom {
  uint32_t state = 0;

  int32_t below(int32_t limit);  // 0 to limit - 1; takes one number also for a limit of 0 or 1
  // 0 to limit - 1 as a share of the limit, without a remainder; takes no number for a limit of 0. What the decisions of players draw with, from a generator of their own. 0x140A92530
  int32_t share_of(int32_t limit);
  int32_t either_way(int32_t limit);  // below(limit) with either sign (0x1406EAA10); takes two numbers
  bool chance(int32_t percent);       // 0x1406EBF30
  // A whole number from 0 to 99, most often near 50 x (1 + middle). Values outside are drawn again.
  int32_t bell(float width, float middle);

 private:
  uint32_t next();
};

}  // namespace pes::match
