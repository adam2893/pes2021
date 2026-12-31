// What a goalkeeper decides at a penalty: shortly before the taker's foot meets the ball he guesses a side or stays, after the kick he goes there, and a moment later he looks where the ball really goes.
// Source: PES2021.exe 1.01.00, 0x142114940; the question whether he could have it there, 0x140590C90, is SaveWays::has_it_there.
// fidelity: exact against the original function run in the emulation oracle, with made-up situations and made-up answers (keeper_penalty_check.py).
// Not included: the dive that a user orders himself (work 83).
#pragma once

#include "match/keeper_mind.h"

namespace pes::match {

struct MatchRandom;

// Part of the match state: plain values, no padding.
struct PenaltyGuess {
  static constexpr int32_t kStays = 2;
  int32_t side = kStays;                     // 0 to positive z, 1 to negative z
  Vec3 towards{0.0f, -1.0f, 0.0f};           // a metre from him to that side; a height below 0: nowhere
};
static_assert(sizeof(PenaltyGuess) == sizeof(int32_t) + sizeof(Vec3));

// The taker is in his kick, and his foot meets the ball in exactly 14 forty-eighths of a second.
bool taker_shows_side(const MatchBoard& board);
// What becomes of `d` in this frame, as decide_save. `helped`: somebody of his side plays with a setting that lets him not guess.
void decide_at_penalty(const KeeperMindView& v, bool helped, SaveWays& ways, PenaltyGuess& guess, MatchRandom& random, KeeperDecision& d);

}  // namespace pes::match
