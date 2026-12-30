// A goalkeeper whom no user moves, from what he sees to the order for his body: what the laws let him do with his hands, how long he still has to wait before he may react, whether he thinks
// in this frame, what he then decides, and what he asks his body for.
// Source: PES2021.exe 1.01.00, 0x14092A340 with 0x140928FC0, 0x14092A010 (what stays of an order while he does not think) and 0x1409CBF30, 0x1409CC210, 0x1409CD0A0 (WaitTimer: he waits).
// fidelity: the questions are exact, each in its own module; that they are put together rightly is compared with recorded shots (docs/me/slice-c.md).
// placeholder: he keeps no place. Until KeeperBasePosition, KeeperPress, KeeperSavingMove, KeeperPreSaveOperation and KeeperAfterCatchMove are ported he stands where he is and looks at the
// ball in all of these works, and so meets only shots that he reaches from there (KeeperOrder::missing tells when the original would do something else).
#pragma once

#include <span>

#include "match/player_frame.h"

namespace pes::match {

struct KeeperOrder {
  PlayerOrder order;
  bool missing = false;            // he would do something here that is not ported
};

// Once a frame, before his body moves. `level`: of the computer, a hundred for each of the seven.
KeeperOrder keeper_order(MatchState& state, int32_t player, std::span<const PlayerTraits, 22> traits, const MoveMatch& match, const PlayerSetting& setting, int32_t level);

}  // namespace pes::match
