// A man runs into the box while a cross may come: he waits before it, comes in past whoever looks after him, looks for the place with the most room, and offers himself for the ball. Who does it, and for
// which post, the team decides (run_to_cross.h).
// Source: PES2021.exe 1.01.00, the behaviour "centering" (CenteringGet, work 38, method table 0x142630730): its frame 0x14098DF70, the stages 0x14098F780, the manner 0x14098E2A0, the pace 0x140987360, the
// action 0x140986CF0, the look 0x1409850E0, the style 0x140987220. The names are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (run_into_box_live.py), for everything but the shortcuts.
// shortcut: no gestures (0x140992EC0, 0x140640890): he never lifts his arm for the ball; needed with the other gestures (order +2260).
#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

#include "match/pitch_cells.h"
#include "match/run_past.h"

namespace pes::match {

// What he reads beside what the team reads when it chooses the runs. Everything is as it was published in the frame before.
struct RunIntoBoxSight {
  const RunSight* runs = nullptr;
  const PitchCells* cells = nullptr;         // how much room the other team leaves
  std::array<bool, kShapeMen> in_front{};    // he has his place in the front row when the team has the ball (ShapeRow::attack)
  std::array<bool, kShapeMen> roams{};       // and the original makes an exception for him, by his number in the roster (972): he looks for his place all over the box
  std::array<int32_t, kShapeMen> broke_away{};     // the last frame in which he broke away (ActB +5288)
  std::array<Vec3, kPlayersOnPitch> meets_ball{};  // where each of them means to meet the ball (ActB +5140)
  OpenWays ways;                             // of the man with the ball
  int32_t holder_since = 0;                  // ActionState +49 of who has the ball (open)
};

// What he keeps while it is his work. Part of the match state: plain values, no padding.
struct RunIntoBoxMemory {
  int32_t stage = 0;                         // RunMan::stage, see BoxStage
  int32_t stage_before = 0;
  int32_t post = 0;                          // ManOrders::next_648, as it was
  int32_t chosen = 0, began = 0, refused = 0;      // frames: when he chose his place, came to this stage, and did not turn as sharply as a new place asked for
  int32_t pace = 3, action = 2;              // of his last order
  int32_t found = false;                     // he has found a place with room in this stage,
  int32_t waits_there = false;               // has come to the place where he waits,
  int32_t goes_past = false, goes_behind = false;  // goes past whoever looks after him, or behind his back,
  int32_t gets_free = false;                 // goes to a place away from him,
  int32_t marker = kNobodyInShape;           // who looked after him when the stage began
  float gap_side = 0;                        // on which side of him the gap is for which he goes: 1 or -1
  Vec3 target, gap;
  int32_t corners = 0, bends = false;        // the way of his last order
  std::array<Vec3, 3> corner;
  float arrives_by = -1;                     // WayPlan::arrives_by
};
static_assert(std::is_trivially_copyable_v<RunIntoBoxMemory>);

// One frame of it. `memory`: as new when he had another work in the frame before.
RunOrder run_into_box(const RunIntoBoxSight& sight, int man, RunIntoBoxMemory& memory, RunTimes& times);

}  // namespace pes::match
