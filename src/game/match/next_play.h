// Where the ball is played next, as all players see it: a little ahead of whoever has it, or the place where somebody gets to it.
// Source: PES2021.exe 1.01.00, 0x1404626A0 for play that runs, and 0x140A4D350.
// fidelity: with an owner of the ball equal to the original's function (press_check.py). shortcut: with a ball that is nobody's the original counts only the player of each
// team who will be there first, and it knows where a player means to take the ball; both come from the times of arrival that the decisions work out (slice D). Until then every
// player counts, and only those who are in a kick or a trap, or in the ball's way. Not ported: restarts and scenes.
#pragma once

#include "match/match_state.h"
#include "match/player_frame.h"

namespace pes::match {

// The first frame of the path in which the ball is as far from where it is now as this place is; 249, or the frame it lands in, when it does not get that far or goes elsewhere.
int32_t frames_to_pass(const BallPath& path, const Vec3& place);

// Where a player could get to a ball that is nobody's. shortcut: the first place on its path that he reaches at a sprint from the first step on; the original also counts how he
// turns, starts and has to reach it (0x140677700, slice D).
Vec3 meets_ball(const BallPath& path, const Vec3& place, float rate);
int32_t frames_to_ball(const BallPath& path, const Vec3& place, float rate);   // and when; never: the last frame of the path

// Match frames until the first player of a side has the ball: frames_to_ball() of the quickest.
int32_t first_at_ball(const MatchState& state, int32_t side, float rate);

// Once a frame, after the ownership is settled.
void expect_next_play(MatchState& state, const MoveMatch& match, const PlayerSetting& setting);

}  // namespace pes::match
