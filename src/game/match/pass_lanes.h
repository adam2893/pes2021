// The men who close the ways of a pass: which opponents the team shuts out while another one has the ball, who of its men does it for each of them, and how he stands in the lane.
// Source: PES2021.exe 1.01.00, 0x140635AB0 with its parts 0x140634AC0 (who is free for it), 0x1406350C0 (which opponents) and 0x140634CB0 (the place in the lane), and the behaviour of work 61 (method table
// 0x142639F18): the way 0x1409C6DA0, the pace 0x1409C6E20, the kind of action 0x1409C6B90, the style 0x1409C6C20. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (lanes_live.py, in_lane_live.py), but for two flags that nobody sets yet: +46857, with
// which the lanes reach farther, and +46816 of the other team, with which there are none.
#pragma once

#include <array>
#include <cstdint>

#include "match/closer_sight.h"
#include "match/walk_pace.h"

namespace pes::match {

// `sight`: everything of both teams as it was published in the frame before. `marks`, `markers` and `orders`: as they are in this frame so far. `shuts_out`: CloserSight::shuts_out of the next frame.
void close_lanes(const CloserSight& sight, const MarkMemory& marks, const MarkerMemories& markers, std::array<int32_t, kShapeMen>& shuts_out, TeamOrders& orders);
// How one of them does it.
CloserOrder stand_in_lane(const CloserSight& sight, int man, RunTimes& times);

}  // namespace pes::match
