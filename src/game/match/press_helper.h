// Who helps the man that the team has sent to the opponent with the ball: a second one who presses him from another side, and keeps the way to somebody else closed while he does.
// Source: PES2021.exe 1.01.00, 0x140634470 with its parts 0x140632BC0 (whom), 0x140632AE0, 0x1406324A0, 0x140632850 and 0x140632320 (on what occasion), 0x140632780 and 0x140632C70 (may anybody), 0x140633940
// (who it is), 0x140633350 (who has to stay with his opponent), 0x140632E70 (is it over) and 0x140633710 (does he still close the way). The names are probable.
// fidelity: as press_helper_live.py says, against the original function in a recorded match, also with the situation changed at random.
#pragma once

#include <array>
#include <cstdint>
#include <type_traits>

#include "match/closer_sight.h"

namespace pes::match {

// On what occasion somebody helps; of the man himself it is MarkMan::presses. 2 does not occur, and 3 cannot be reached.
struct PressOccasion {
  static constexpr int32_t none = 0, forward_pass = 1, at_touch_line = 4, beside_him = 5, goes_in = 6, usual = 7;
};

struct PressSight {
  const CloserSight* closer = nullptr;       // as it was published in the frame before
  const MarkerSight* now = nullptr;          // rows, kinds, attack level and pressing of this frame
  const TeamShape* shape = nullptr;          // of this frame
  const MarkMemory* marks = nullptr;         // as they are in this frame so far,
  const MarkerMemories* markers = nullptr;
  const std::array<int32_t, kShapeMen>* shuts_out = nullptr;
  int32_t sent = kNobodyInShape;             // who has been sent to the ball in this frame, 0 to 21
  int32_t first_at_ball = kNobodyInShape;    // ShapeSight::nearest_to_ball of this frame
  float peak_height = 0;                     // of the ball's first flight
  bool line_mode = false;                    // ShapeSight::line_mode and DefenderSight::goes_in of this frame
  bool goes_in = false;
  std::array<int32_t, kShapeMen> given{};    // RunSight::given of this frame
};

// What a team keeps of it from frame to frame. Part of the match state: plain values, no padding.
struct HelperMemory {
  int32_t whom = kNobodyInShape, sent = kNobodyInShape, helper = kNobodyInShape;   // 0 to 21
  std::array<int32_t, kShapeMen> presses{};  // PressOccasion
  std::array<int32_t, kShapeMen> shuts{};    // whom a man shuts out while he presses, 0 to 21; 255: nobody
  HelperMemory() { shuts.fill(kNobodyInShape); }
};
static_assert(std::is_trivially_copyable_v<HelperMemory> && sizeof(HelperMemory) == (2 * kShapeMen + 3) * sizeof(int32_t));

// One frame of it, after the first man has been sent.
void send_helper(const PressSight& sight, HelperMemory& memory, TeamOrders& orders);

}  // namespace pes::match
