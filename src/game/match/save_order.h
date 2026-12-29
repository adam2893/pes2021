// What a goalkeeper is asked to do when he is to save: his decision (or a test) names the kind of save and where and when he meets the ball.
// Source: PES2021.exe 1.01.00, the part of the action request that 0x14076ECB0 reads.
#pragma once

#include <cstdint>

#include "match/pitch_math.h"

namespace pes::match {

// The original's numbers of the ways to save, which are its action numbers too.
enum class SaveKind : int32_t { catches = 56, runs_out = 57, dives = 58, falls = 59, parries = 60, reacts = 61 };   // names probable
constexpr bool saves(int32_t action) { return action >= 56 && action <= 61; }

struct SaveOrder {
  SaveKind kind = SaveKind::dives;
  Vec3 meets;                                // on the pitch
  int32_t until = 0;                         // frames of the match
  bool close = false, other_close = false;   // two cases of a ball that he has to take at once
  bool penalty = false;                      // the order of kind 72 (name probable)
  bool low_parry = false;                    // meaning not established. Only parries of low balls look at it
  bool penalty_free = false;                 // meaning not established. The limits of a penalty do not hold
  bool more_ways = false;                    // meaning not established. A parry that finds nothing tries the movements of a dive
  bool plain = false;                        // meaning not established. Only the simplest movements at the body
  int32_t now = 0;                           // 0 in all that was seen
};

}  // namespace pes::match
