// How fast the men of a team change from attack to defence and back once the ball has changed sides. See shape_turnover.cpp.
#pragma once

#include <array>
#include <cstdint>

#include "match/team_shape.h"

namespace pes::match {

// What a team keeps of its last turnover.
struct Turnover {
  std::array<float, kShapeMen> share{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};   // of each man: how far he has gone over to the shape of now, 0 to 1 (+548)
  std::array<float, kShapeMen> at_change{};                             // his share when the ball changed sides; above 0 if the team won it, below if it lost it
  uint32_t frames = 0;                                                  // since then (+536)
  int32_t hemmed_in_at = -1;                                            // the frame in which the team last had the ball shut in; -1: never
};

// The shares of this frame. `mixes`: the match runs long enough; or else everybody belongs to the shape of now. `changed`: the ball has changed sides. 0x1404FEDC0
void follow_turnover(const ShapeSight& sight, const TeamShape& shape, bool mixes, bool changed, int32_t frame, Turnover& turnover);

// The team without the ball has shut in whoever has it, or is first at a ball that nobody has. 0x1404F52E0
bool presses_at_once(const ShapeSight& sight);

// Can `man` get to the way of a ball that goes from `from` to `to` with so many metres a second? His distance from that way, or -1. 0x14069CD40 with its last
// argument 1; `target`, who should get the ball, does not count as in the way.
float cuts_way(const Vec3& from, const Vec3& to, const Vec3& target, const Vec3& man, float speed, float rate, bool target_counts = true);

}  // namespace pes::match
