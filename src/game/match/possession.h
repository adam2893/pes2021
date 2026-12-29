// When the owner of the ball loses it without anybody touching it: it has got away from him, an opponent is nearer, or his kick has not met it.
// Source: PES2021.exe 1.01.00, 0x140A19290 (while the match runs) with 0x140A17E50; asked by 0x140A179C0 once a frame, before the players act, when nobody has touched the
// ball in the frame before. What a touch does to the ownership (0x140A18810) is told where the touch happens.
// fidelity: the rules equal the original's function (contact_check.py possession). Not ported: an opponent who is on his way to the ball and will be there 0.2 s earlier
// (that comes from where everybody expects to meet the ball, which the decisions work out); skill moves in their step 26; a touch by somebody else that leaves the owner
// what he is (0x140A19290 has rules for it; in play every such touch ends the ownership at once); restarts and scenes.
#pragma once

#include "match/match_state.h"
#include "match/player_frame.h"

namespace pes::match {

// An opponent of the owner.
struct BallRival {
  Vec3 place;
  float facing = 0;
  int32_t action = 2;
};

struct BallOwner {
  int32_t action = 2, frame = 0, touch = 0;  // frame of his clip, and of the touch the action is about; 0: none
  bool lets_go = false;                      // a kick that was broken off
  int32_t gait = 0;                          // MoveNeighbour::gait
  float facing = 0, way = 0;                 // way: that his action goes
  Vec3 place, step;                          // step: metres of the last frame
  Vec3 ball, ball_next;                      // now, and in the next frame
  bool touched_last = true;                  // he was the last to touch the ball
  bool by_tackle = false;                    // and that touch was a tackle
  const BallRival* beside = nullptr;         // the opponent nearest to him
  const BallRival* at_ball = nullptr;        // the opponent nearest to the ball
};
bool loses_ball(const BallOwner& owner, float rate);

// The log of the touches and of who had the ball (0x140A179C0), and the side that has it (0x1404FE9C0), once a frame after that.
void remember_ball(MatchState& state, const MoveMatch& match);
// For the frame that has just begun (begin_frame); remembers it, too.
void settle_possession(MatchState& state, const MoveMatch& match, const PlayerSetting& setting);

}  // namespace pes::match
