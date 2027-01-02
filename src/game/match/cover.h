// The two men who cover the first one at the ball, one on each side of him: whom the team sends, and where they stand, behind him and nearer to the own goal.
// Source: PES2021.exe 1.01.00, 0x1406315B0 with its parts 0x140630150 (is the first man between the ball and the goal), 0x14062EF30 and 0x14062D350 (where he will be, and in front of which row), 0x140632210
// (is he near enough), 0x140631DE0, 0x14062F2B0 and 0x14062C5A0 (the two places), 0x14062F8C0 (which sides need somebody), 0x140631CB0, 0x14062E240 and 0x14062D9A0 (who it is), 0x140631B60 (how soon), 0x14062CCF0,
// 0x140631160, 0x140631420 and 0x14062D150 (the place of the man chosen). The names, and with them what the numbers stand for, are probable.
// fidelity: as cover_live.py says, against the original function in a recorded match, also with the situation changed at random.
// A place here is the place on the pitch times `up`, as in the shape of a team. Side 0 is the one with the smaller z.
#pragma once

#include <array>
#include <cstdint>
#include <span>

#include "match/closer_sight.h"

namespace pes::match {

// The section defenceCover.o of constant_team, and one number of defence.o. With each its place in the original's block, eight bytes more than in the section. Metres, degrees and percent.
struct CoverTuning {
  float turns_to_goal = 0;                   // +12, percent: near the own goal line the two places turn with the way to the goal
  float beaten_turned = 0;                   // +16
  float comes_nearer = 0;                    // +20
  float with_holder = 0;                     // +28: how far they shift with a run across the pitch
  float far_at_side = 0;                     // +32
  float way_low = 0, way_high = 0;           // +44, +48: where the place of the side 1, or 0, turns to when the first man comes back
  float reach = 0, reach_now = 0;            // +56, +60: from the place to where his team has the man, and to where he is
  float less_at_line = 0;                    // +64
  float near_width = 0, far_width = 0;       // +68, +72: of two fans from the ball to the own goal,
  float near_length = 0, far_length = 0;     // +76, +80: and how far they reach
  float wing_turn = 0;                       // +84
  float metres_more = 0;                     // +88
  float way_at_side = 0, way_inside = 0, way_beaten = 0;   // +92, +96, +100: from the way home
  float metres = 0;                          // +104
  float past_row_kept = 0, past_row = 0;     // +112, +116
  bool takes_nearer = false;                 // +124
  float before_midfield = 0;                 // +128
  float midfield_to_line = 0;                // +132, percent
  float least = 0;                           // +136
  float waits = 0;                           // defence.o +140: frames, for two who do not know each other
};
CoverTuning decode_cover_tuning(std::span<const uint8_t> defence_cover, std::span<const uint8_t> defence);

// What the team settles in one of these frames, one in four. Part of the match state, like CoverMemory: plain values, no padding.
struct CoverPlan {
  int32_t first = kNobodyInShape;            // the man at the ball, 0 to 10
  Vec3 place;                                // where he will be, on the pitch
  int32_t row = 3;                           // before which row that is, see ShapeRow; 3: not known
  std::array<int32_t, 2> man{kNobodyInShape, kNobodyInShape};   // who covers him on each side,
  std::array<Vec3, 2> spot{};                // and where
  int32_t sides = 0;                         // a bit for each side that needs somebody
  int32_t close = false;                     // he is near the ball, and the ball near enough
  int32_t behind = false;                    // he is between the ball and the own goal
};
struct CoverMemory {
  CoverPlan plan;                            // of the last time
  std::array<int32_t, 2> had{kNobodyInShape, kNobodyInShape};
  int32_t had_first = kNobodyInShape;
  std::array<int32_t, 2> waits{};            // so many times more until a new man goes
};
static_assert(sizeof(CoverMemory) == 21 * sizeof(int32_t));

// `sight`: everything of both teams as it was published in the frame before. `orders`: what the team has told its men in this frame so far.
void cover_first_man(const CloserSight& sight, CoverMemory& memory, TeamOrders& orders);
// This one of the own men, 0 to 10, is or soon will be between the ball and the own goal. `before`: he was in the last frame. 0x140630150
bool is_goal_side(const CloserSight& sight, int32_t man, bool before);

}  // namespace pes::match
