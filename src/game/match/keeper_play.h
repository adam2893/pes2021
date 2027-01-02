// A goalkeeper, from what he sees to the order for his body: what the laws let him do with his hands, how long he still has to wait before he may react, whether he thinks
// in this frame, what he then decides, and what he asks his body for.
// Source: PES2021.exe 1.01.00, 0x14092A340 with 0x140928FC0, 0x14092A010 (what stays of an order while he does not think), 0x1409F1F20
// with 0x1409F4580 (the request for his way) and 0x1409CBF30, 0x1409CC210, 0x1409CD0A0 (WaitTimer: he waits).
// fidelity: the questions are exact, each in its own module; that they are put together rightly is compared with recorded shots (docs/me/slice-c.md).
// placeholder: while an order to clear the ball waits he goes for it also where the original lets him run to meet it (PassGet, slice D).
// With the ball in his hands he does what a user tells him, or what his side's computer has thought of (keeper_hands.h); without either he only walks up with it.
// PlayerDecision::missing tells when the original would do something else.
#pragma once

#include <span>

#include "match/player_frame.h"

namespace pes::match {

// After settle_side(): which of the goalkeepers claim the ball.
void settle_claims(MatchState& state, const MoveMatch& match, const PlayerSetting& setting);
// Once a frame, when it is his turn to decide. `level`: of the computer, a hundred for each of the seven. `command`: of the user who steers him while he has the ball in his hands;
// `in_hands`: or else what play_from_hands() says, and KeeperPlay::plan goes with it.
PlayerDecision keeper_order(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, const PlayerCommand* command = nullptr,
                            std::optional<KeeperTask> in_hands = {});

}  // namespace pes::match
