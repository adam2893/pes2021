// What a goalkeeper is asked to do when he is to save: his decision (or a test) names the kind of save and where and when he meets the ball.
// Source: PES2021.exe 1.01.00, the part of the action request that 0x14076ECB0 reads.
#pragma once

#include <array>
#include <cstdint>

#include "match/pitch_math.h"

namespace pes::match {

// The ways to save, by the names of the original's classes: Catch, Punch, Deflect, SnapUnder, ScoopOut, Block. The numbers are its action numbers too.
enum class SaveKind : int32_t { catches = 56, punches = 57, deflects = 58, snaps_under = 59, scoops_out = 60, blocks = 61 };
constexpr bool saves(int32_t action) { return action >= 56 && action <= 61; }

struct SaveOrder {
  SaveKind kind = SaveKind::deflects;
  Vec3 meets;                                // on the pitch
  int32_t until = 0;                         // frames of the match
  bool close = false, other_close = false;   // two cases of a ball that he has to take at once
  bool late_block = false;                   // the work "block late", number 72: a shot from so near that he can only throw himself at it (probable)
  bool low_parry = false;                    // an opponent can have the ball within a second. Only parries of low balls look at it
  bool late_free = false;                    // meaning not established. The limits of a late block do not hold
  bool more_ways = false;                    // meaning not established. A parry that finds nothing tries the movements of a dive
  bool may_hold = false;                     // a ball that his hands meet stays in them
  bool plain = false;                        // meaning not established. Only the simplest movements at the body
  bool at_pace = false;                      // only a movement that meets the ball at nearly the pace it was recorded with; other_close asks for that, too
  std::array<uint8_t, 3> unused{};           // no padding: a copy lies in the match state
  int32_t now = 0;                           // 0 in all that was seen
};

}  // namespace pes::match
