// A ball that is above a goalkeeper: how long it stays there, and whether it counts as a high one for him.
// Source: PES2021.exe 1.01.00, 0x1405082D0, 0x140507770, 0x1405083A0.
// fidelity: exact against the original functions run in the emulation oracle, as parts of the rules that ask them (keeper_place_check.py, save_judge_check.py, keeper_out_check.py).
#pragma once

#include <cstdint>

#include "match/match_board.h"

namespace pes::match {

// The ball does not come down to where he can reach it within the next second or so. 0x1405082D0
bool stays_high(const MatchBoard& board, int32_t player);
// When it is down at his reach again. 0x140507770
int32_t frames_down(const MatchBoard& board, int32_t player);
// Whoever is first at it has to jump for it, or it stays high until he is there. 0x1405083A0
bool high_ball(const MatchBoard& board, int32_t player);

}  // namespace pes::match
