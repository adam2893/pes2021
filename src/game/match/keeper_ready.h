// A goalkeeper gets ready for a shot: from when an opponent is about to kick, what he looks at, where he shifts to and how long the movement for it has.
// Source: PES2021.exe 1.01.00, KeeperPreSaveOperation (0x1409E6870).
// fidelity: exact against the original function run in the emulation oracle, with made-up situations (keeper_ready_check.py). Not included: the stick of a user who steers him at a penalty.
#pragma once

#include <optional>

#include "match/keeper_penalty.h"

namespace pes::match {

// What this work keeps from frame to frame. Plain values.
struct ReadyMemory {
  int32_t begun = false, moves = false;   // `moves`: his body has begun with it; once it is over the work is done
  Vec3 looks_at;
};
struct ReadyOrder {
  Vec3 target, looks_at{0.0f, -1.0f, 0.0f};   // at a penalty he is told nothing to look at
  int32_t frames = 0;                     // match frames until the shot, as he judges it when he begins
  bool stands = false;                    // a penalty, and it is too early
};
// Nothing: he has done it. `guess`: where he means to go at a penalty.
std::optional<ReadyOrder> get_ready(const MatchBoard& board, int32_t player, float attack_side, const PenaltyGuess& guess, ReadyMemory& memory);

}  // namespace pes::match
