// A goalkeeper's own way of moving (keeper_move.h) in one frame of the match: what he sees of it, and what he keeps.
// Source: PES2021.exe 1.01.00, 0x1406B8340.
// fidelity: behavioural; the rules themselves are exact, what they look at is not complete (see the shortcuts in player_frame_keeper.cpp).
#pragma once

#include <optional>

#include "match/player_frame.h"

namespace pes::match {

// Empty: he moves like everybody else, perhaps with another MoveSituation::speed_class.
std::optional<MoveResult> move_as_keeper(MatchState& state, const PlayerOrder& order, const PlayerTraits& traits, MoveSituation& around, const PlayerSetting& setting);

}  // namespace pes::match
