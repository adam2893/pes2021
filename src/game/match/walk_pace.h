// How fast a man goes to his place in the team's shape: 1 walks to 4 sprints. Source: PES2021.exe 1.01.00, 0x1409586B0.
#pragma once

#include <cstdint>

#include "match/ball_meeting.h"
#include "match/walk_sight.h"

namespace pes::match {

// Of a man who holds the shape. 0x1409589F0
int32_t holding_pace(const WalkSight& sight, int man, const Vec3& target, RunTimes& times);
// Of a man who goes with the attack. 0x140958D00
// `first_point`: where he goes first on his way there.
// What it takes to hold back before the offside line (hold_before_line.h). Without it he does not.
struct RunRules;
struct HoldsBack {
  const RunRules* rules = nullptr;
  const Walker* way = nullptr;               // the one that has just been laid for him
};
int32_t joining_pace(const WalkSight& sight, int man, const Vec3& target, const Vec3& first_point, RunTimes& times, const HoldsBack& holds = {});
// The own goalkeeper has the ball in his hands, and there is time. 0x14095ABD0
bool waits_for_keeper(const WalkSight& sight, int man, const Vec3& target);
// The pace of holding_pace() when he is tired or defends badly: he spares himself over short ways. 0x1405C0B90
int32_t spared_pace(const WalkSight& sight, int man, const Vec3& target, int32_t pace);

}  // namespace pes::match
