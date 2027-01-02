// Where a man goes who looks after somebody: between him and the own goal, the closer the more he matters, and held back by the line of the defence and the duties of his row.
// Source: PES2021.exe 1.01.00, 0x140628400 with 0x140625BF0 (does he see him), 0x140623750 (the place), 0x1406216A0 (how much he matters), 0x140625E00 (how far forward), 0x140622A80 (the line that
// holds him back), 0x1406276B0 (how far to the side), 0x1406291F0 and 0x140628980 (what he goes by when he does not see him). The names, and with them what the numbers stand for, are probable.
// fidelity: exact against the original functions in a recorded match, also with the situation changed at random (mark_place_live.py).
// shortcut: only while the match runs. What restarts change (among it 0x1406228E0, 0x140628C80, 0x140510A70, the kinds of restart in 0x140625E00) belongs to slice E.
#pragma once

#include <array>
#include <cstdint>

#include "match/marking.h"

namespace pes::match {

struct MarkerMan {
  float view = 180;                          // degrees to each side in which he sees what goes on (ActB +0x128; probable)
  int32_t speed = 0;                         // his ability (live +39)
  bool marks_strictly = false;               // bit 22 of his skills (probable)
  int32_t kind = 0, row = 0;                 // WalkMan::kind, and his row in the defending shape, as they are in this frame
};
struct MarkerOther {
  int32_t speed = 0;
  bool steered = false;                      // by a user
  bool waited_for = false;                   // 0x140A64260: a user's man waits for the ball (open)
  bool flag_3 = false;                       // ActionState +8 bit 3 (open)
};
// Everything of both teams is as it was published in the frame before, if nothing else is said.
struct MarkerSight {
  const MarkSight* marks = nullptr;
  std::array<MarkerMan, kShapeMen> men;
  std::array<MarkerOther, kShapeMen> others;
  std::array<int32_t, kShapeMen> followed{}; // whom each man looked after before this frame, 0 to 21; 255: nobody
  int32_t level = 0;                         // +41620: how good the computer plays, 0 to 600
  int32_t since_turnover = 0;                // +536: frames since the ball changed sides (Turnover::frames)
  // As they are in this frame.
  int32_t attack_level = 2;
  bool presses = false, secures_result = false;
  int32_t press_frames = 0, set_on = kNobodyInShape;
  bool after_set_piece = false;              // a set piece still goes on after it has been taken (0x140A533A0 with 1)
  bool flag_5320 = false;                    // match +5320 of the other side is 1: then everybody stands close after the kick-off (open)
  Vec3 ball_in_tenth;                        // the ball in a tenth of a second
};

// What a team keeps of a man who looks after somebody. Part of the match state: plain values, no padding.
struct MarkerMemory {
  Vec3 place;                                // where he goes (+1412)
  int32_t saw = kNobodyInShape;              // the one whom he has seen last, 0 to 21,
  Vec3 went, stood;                          // how that one went, metres in a frame, and the place that followed from it
  int32_t sees = 0;                          // +1544: he sees him in this frame
  int32_t cuts_off = 0;                      // +1555: he stands in the way of the ball to him
  int32_t alone = 0;                         // +47300: nobody else is near him; WalkMan::marks_closely of the next frame
  float matters = 0;                         // +47156: percent
};
static_assert(sizeof(MarkerMemory) == 14 * sizeof(int32_t));
using MarkerMemories = std::array<MarkerMemory, kShapeMen>;

// One frame of it, after the tasks have been given.
void place_markers(const MarkerSight& sight, MarkMemory& marks, MarkerMemories& memory, TeamOrders& orders);

}  // namespace pes::match
