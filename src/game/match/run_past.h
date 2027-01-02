// A full back goes past the man with the ball on the outside: where he runs to, when he waits behind the line of the others, by which way he gets there, how fast, and where he looks. Who does it, and
// when he gives it up, the team decides (run_overlap.h).
// Source: PES2021.exe 1.01.00, the behaviour "overlap" (ActionOverlapSB, work 39, method table 0x1426369B0): the place 0x140994090 with 0x1409A5EF0 (whether he waits) and 0x14099BED0 (where), the way
// 0x140994C30, the manner 0x1409959B0 with the pace 0x140995400 and 0x140995510, the look 0x140993EB0 with 0x14063EA80, the style 0x140994070. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (run_past_live.py), for everything but the two shortcuts.
// shortcut: whoever would run offside before the ball can be played does not slow down (0x140592120); needed before matches are compared with the original's. The same is open in walk_joining.cpp.
// shortcut: his way does not lead round the others (0x140518CD0); as for all men.
#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

#include "match/runs.h"
#include "match/walk_pace.h"

namespace pes::match {

// What he reads beside what the team reads when it chooses the runs. Everything is as it was published in the frame before.
struct RunPastSight {
  const RunSight* runs = nullptr;
  int32_t had_it_last = kNobodyInShape;      // who had the ball before whoever has it now, or before it came free
  bool goes_straight = false;                // +46851 (open)
  int32_t play = 0;                          // WalkSight::idea
  std::array<int32_t, kShapeMen> in_play{};  // +36136: what each man has to do in the play that the team has in mind (open)
  uint32_t crowds_wing = 0;                  // the men of the team who stand with too many opponents on one wing, one bit for each (kept +150816, probable)
  std::array<int32_t, 2> paired{kNobodyInShape, kNobodyInShape};   // kept +149792 (open)
  std::array<bool, 180> open_ways{};         // from the ball in steps of two degrees: no opponent is in the way (kept +150634, probable)
};

// What he keeps while it is his work. Part of the match state: plain values, no padding.
struct RunPastMemory {
  int32_t stage = 0;                         // RunMan::stage: 0 he looks for the way, 1 he goes inside, 2 he goes straight on
  int32_t waits = false;                     // he has waited behind the line; stays so until the work is over
  int32_t begun = false;                     // he is on a way that this work has laid
};
static_assert(std::is_trivially_copyable_v<RunPastMemory>);

// `keeps_way`: he stays on the way he is on.
struct RunOrder : CloserOrder {
  bool keeps_way = false;
  bool eases = false;                        // he may come to his place at his ease (ease_off)
  bool breaks_away = false;                  // he starts from a stand to get free: order +3636, from which ActionState +8 bit 3 comes (probable)
};

// One frame of it. `memory`: as new when he had another work in the frame before.
RunOrder run_past(const RunPastSight& sight, int man, RunPastMemory& memory, RunTimes& times);
// Where a man looks who runs to `target` without the ball: at the ball, if he need not turn his head too far for it. 0x14063EA80
Vec3 looks_on_run(const CloserSight& sight, int man, const Vec3& target);

}  // namespace pes::match
