// A goalkeeper gets ready for a shot: from when an opponent is about to kick, what he looks at, where he shifts to and how long the movement for it has.
// Source: PES2021.exe 1.01.00, KeeperPreSaveOperation (0x1409E6870).
// fidelity: exact against the original function run in the emulation oracle, with made-up situations (keeper_ready_check.py). Not ported: penalties (slice E).
#pragma once

#include <optional>

#include "match/match_board.h"

namespace pes::match {

// What this work keeps from frame to frame. Plain values.
struct ReadyMemory {
  int32_t begun = false, moves = false;   // `moves`: his body has begun with it; once it is over the work is done
  Vec3 looks_at;
};
struct ReadyOrder {
  Vec3 target, looks_at;
  int32_t frames = 0;                     // match frames until the shot, as he judges it when he begins
};
// Nothing: he has done it.
std::optional<ReadyOrder> get_ready(const MatchBoard& board, int32_t player, float attack_side, ReadyMemory& memory);

}  // namespace pes::match
