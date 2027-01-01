// What a team that has lost the ball keeps of who defends in which row. See shape_duties.cpp.
#pragma once

#include <array>
#include <cstdint>

#include "match/team_shape.h"

namespace pes::match {

// A wide man of whom two rows have a part (instruction 16).
struct WideDuty {
  int32_t man = kShapeMen;
  int32_t back = false;                         // between midfield and defence; or else between the front row and midfield
  float share = 0;                              // of the row in front or, `back`, of the midfield; 0 to 1
};

// Rows are numbers here, 0 to 2, and 3 for nobody's.
struct DefendingRows {
  std::array<Seat, kShapeMen> now{};            // +8
  std::array<Seat, kShapeMen> home{};           // +96: by his role
  std::array<Seat, kShapeMen> last{};           // +184
  std::array<Seat, kShapeMen> own{};            // +272: home, with the guests of the row counted
  std::array<int32_t, kShapeMen> frames{};      // +360: how long he has had a duty
  int32_t pause = 0;                            // +404: frames until two men may exchange their duties again
  uint32_t exchanged = 0;                       // +420: a bit for each man who got another seat in the last frame
  uint32_t left_out = 0;                        // +428: and for each defender who was too far up the pitch
  int32_t started = false;                      // +432
  std::array<WideDuty, 2> wide{};               // +436, +444, +452
  int32_t wide_count = 0;                       // +460
};
static_assert(sizeof(DefendingRows) == 4 * kShapeMen * 2 * sizeof(int32_t) + (kShapeMen + 5) * sizeof(int32_t) + 2 * 3 * sizeof(int32_t));

void keep_duties(const ShapeSight& sight, const TeamShape& shape, DefendingRows& rows);   // 0x1405CE4F0

}  // namespace pes::match
