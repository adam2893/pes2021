// A goalkeeper throws himself to one side of his goal at a penalty: the point he dives to, whether he comes to the ball on the way, and when he plays it away from there.
// Source: PES2021.exe 1.01.00, 0x14058EEE0 (the point), 0x140590C90 with 0x140591210 (comes to it), 0x1405887E0 (plays it away).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (save_ways_check.py). A user's own dive asks the last one in a stricter way,
// which is not here.
#pragma once

#include <cstdint>
#include <optional>

#include "match/save_judge.h"

namespace pes::match {

// `way`: 0 or 180 degrees along his line, or any other that he is on. Not further than he gets in one dive, unless `all_the_way`.
Vec3 dive_point(const MatchBoard& board, const BoardPlayer& he, float way, bool all_the_way);

// The first frame in which the ball is near enough to him on that way. `surely`: a slow ball, before it is at the line, and soon.
std::optional<int32_t> meets_on_dive(const SaveSituation& s, const SaveJudgeView& view, float way, bool surely);

struct DiveParry {
  std::optional<int32_t> frame;   // the first that suits, or else the first for which there is no time left
  int32_t spare = -1;             // match frames that he could still wait for one that comes too early now, the last of them
};
DiveParry parries_on_dive(const SaveSituation& s, const SaveJudgeView& view);

}  // namespace pes::match
