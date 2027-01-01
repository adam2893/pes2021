// How a player whom a user steers wants to go on with a ball that he takes (whether he may take it: take_ball.h).
// Source: PES2021.exe 1.01.00, 0x1409F8A50 (the trap under way asks it again in every frame, 0x1409F4A30), 0x1409FBCE0 (a ball that has just come off somebody).
// fidelity: ported for a steered player. Not included: first touches asked for with the second stick, what only the computer asks for.
#pragma once

#include <cstdint>

#include "match/player_command.h"
#include "match/trap_choice.h"

namespace pes::match {

struct TakenBall {
  const MoveSituation& around;        // the player before this frame
  const PlayerMovement& motion;
  const PlayerCommand& command;       // of this frame,
  const PlayerOrder& asked;           // and what order_from makes of it
  const TrapConstants& constants;
  int32_t frames_to_touch = 0;        // of his present clip, less than 0 after it
  int32_t way_speed = 0;              // of the way he was sent on in the last frame (PlayerAction::pace); 0 without one
};
TrapOrder trap_order(const TakenBall& ball);

}  // namespace pes::match
