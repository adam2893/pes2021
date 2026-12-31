// Whether a goalkeeper leaves his place and goes for the ball himself, before it is a matter of a save.
// Source: PES2021.exe 1.01.00, 0x142115100 with 0x1421162C0 (nobody has the ball), 0x142115620 (an opponent has it) and 0x1421153C0 (a team-mate has it).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations (keeper_out_check.py). Left out: that he calls for the ball (byte 96 of his order, 25), a rule for
// one goalkeeper alone (player 33185) and a mode of the game in which he always comes (0x14234E8E0).
#pragma once

#include "match/keeper_mind.h"
#include "match/match_state.h"

namespace pes::match {

struct KeeperOutView {
  const KeeperMindView& mind;
  const BallHistory& history;
  const NextPlay& next;
  bool goes_out = false, stays_near = false; // as KeeperPlaceView
  bool alone = false;                        // left_alone()
  bool helped = false;                       // as ReactionScene
  int32_t level = 0;                         // as ReactionView
  int32_t phase_frames = 0;                  // since the phase of the match began
};
// Makes KeeperTask::presses of a decision that leaves it open (none, or presses), or lets it be. KeeperMemory::comes_out says whether he goes.
void leaves_for_ball(const KeeperOutView& v, KeeperDecision& d, KeeperMemory& m);

}  // namespace pes::match
