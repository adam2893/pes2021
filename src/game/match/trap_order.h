// A player whom a user steers and a ball that is nobody's: whether he may take it now, and how he wants to go on with it.
// Source: PES2021.exe 1.01.00, 0x1409F8220 with 0x1409FA400 and 0x1409FA720 (whether), 0x1409F8A50 (how; the trap under way asks it again in every frame,
// 0x1409F4A30), 0x1409FBCE0 (a ball that has just come off somebody).
// fidelity: ported for a steered player whom nobody disturbs. Not included: restarts, a ball that somebody else is about to take or that is meant for another
// player, message 0x3A (it lifts the rule that a kick on its way is finished first), first touches asked for with the second stick, what only the computer asks for.
#pragma once

#include <cstdint>

#include "match/player_command.h"
#include "match/trap_choice.h"

namespace pes::match {

struct LooseBall {
  const MoveSituation& around;        // the player before this frame
  const PlayerMovement& motion;
  const PlayerCommand& command;       // of this frame,
  const PlayerOrder& asked;           // and what order_from makes of it
  const TrapConstants& constants;
  int32_t frames_to_touch = 0;        // of his present clip, less than 0 after it
  int32_t way_speed = 0;              // of the way he is on (CommandMemory::speed); 0 without one
  uint8_t ball_winning = 40;             // ability 30, name from its use here
  bool nearest_of_team = true;
};

// Whether he may take the ball in this frame, if a movement for it can be found.
bool may_take_ball(const LooseBall& ball);
// How he would go on.
TrapOrder trap_order(const LooseBall& ball);

}  // namespace pes::match
