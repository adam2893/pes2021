// How a player moves as the others see it: the kind of gait that his action publishes at the end of its frame, 1 to 5 (MoveNeighbour::gait).
#pragma once

#include "match/match_state.h"

namespace pes::match {

// Of a player who runs or stands without the ball. 0x1406D8BF0
int32_t gait_of(const PlayerMovement& motion, float kmh);
// Of one who dribbles by the table. 0x140806E00
int32_t gait_of(const TableDribbleMemory& table);
// Of any player: running as above, dribbling by the kind of step (0x1407C4FA0) or as above, trapping by the pace he ends with (0x14079DBB0), otherwise 0.
int32_t gait_of(const MatchState& state, size_t player, const anim::AnimationData& animation, float rate);

}  // namespace pes::match
