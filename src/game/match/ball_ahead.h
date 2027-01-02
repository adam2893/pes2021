// How far from him a player has the ball when he plays it, as he reckons before he has chosen a movement: he runs to a place that is so much short of the ball.
// Source: PES2021.exe 1.01.00, 0x1406B3CB0 with 0x140797EE0 (a trap: the class CTrapDistAnimeInfo) and 0x14071C490 (a kick).
#pragma once

#include <optional>

#include "match/trap_choice.h"

namespace pes::match {

struct AheadQuestion {
  int32_t pace = 0;              // he comes with, 1 to 4
  int32_t pace_after = 0;        // and means to go on with, as TrapOrder::pace_after
  float way = 0;                 // that he comes on, degrees
  float height = 0;              // of the ball, metres
  int32_t frame = 0;             // in which he plays it
  float kick_way = 0;            // where a kick is to go to, degrees
};

// Metres, x to his side and z ahead, in the axes of his way. Nothing for an action that says nothing of it: only traps (7) and kicks (8 to 10) do.
// shortcut: of a kick the first of two answers, which fails only for a ball 101 m up in the air; 0x14071C320, the second, is not ported.
std::optional<Vec3> ball_ahead(const PlayerMovement& motion, const TrapView& view, int32_t action, const AheadQuestion& question);

}  // namespace pes::match
