// A man whom a touch of the ball has surprised: until his reaction time (reaction_time.h) is over he goes on with what he was doing, more slowly after half a second, and stops before he runs into something
// that he should have answered to.
// Source: PES2021.exe 1.01.00, the behaviour of the work 17, method table 0x142631A30: the frame 0x1409CBF30, the place 0x1409CC210 with 0x1409CCFD0, the manner 0x1409CD0A0 and the look 0x1409CC130.
// The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (wait_live.py).
// shortcut: the branches of a goalkeeper and of a man whom a user steers are left out; add them when one of these waits for this reason.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/match_board.h"
#include "match/match_state.h"
#include "match/wait_memory.h"
#include "match/way_plan.h"

namespace pes::match {

inline constexpr int32_t kWaitsToReact = 17;   // kind of work

struct WaitSight {
  const MatchBoard& board;
  int32_t player = 0;
  int32_t since = 0;                         // BallPlanView::since
  int32_t had_it = kNoPlayer;                // who had the ball before the one who has it now, or before it was nobody's
  std::span<const BallHistory::Touch> touches;   // newest first
  int32_t receiver = kNoPlayer;              // of the last touch, if it was a pass
  bool plays_now = false;                    // his own action touches the ball in this frame
  const WayPlan& way;                        // the way he is on
  int32_t task = 0, next_task = 0;           // what his team has told him
  int32_t task_frames = 0;                   // for how long his work has been the same
  Vec3 covers;                               // covered_place(), for a man who marks or closes a pass
  bool keeps_eyes = false;                   // the constant at +56 of pes15Test.o (the name is a guess)
};
struct WaitOrder {
  Vec3 target, looks_at;
  int32_t pace = 0, action = 2;
};
WaitOrder wait_to_react(const WaitSight& sight, WaitMemory& memory);

}  // namespace pes::match
