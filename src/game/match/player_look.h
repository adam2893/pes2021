// Whether a player turns his upper body to what he looks at. What that is his decision chooses (MatchState::gazes).
// Source: PES2021.exe 1.01.00, 0x1406F0C20 (moving), 0x1407C1AD0 (dribbling); in every other action of these the waist stays as the clip has it (0x14079C130,
// 0x140726C80, 0x1407E06D0, 0x14073DD10).
// fidelity: behavioural. Not here: the gestures of arms and head, some of which hold the waist still, two volleys and a feigned pass that turn it.
#pragma once

#include <optional>

#include "match/player_dribble.h"
#include "match/player_move.h"

namespace pes::match {

// Where he turns to; nothing: he does not. `gaze`: what he looks at, if anything. `clip_frames`: how long the clip has played that he is in now.
std::optional<Vec3> turns_moving(const std::optional<Vec3>& gaze, const PlayerMovement& motion);
std::optional<Vec3> turns_dribbling(const std::optional<Vec3>& gaze, const PlayerMovement& motion, DribbleStep step, int32_t clip_frames, const MoveSituation& situation);

}  // namespace pes::match
