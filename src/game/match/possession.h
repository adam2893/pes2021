// When the owner of the ball loses it without anybody playing it: it has got away from him, an opponent is nearer, his kick has not met it, or it has hit a body.
// Source: PES2021.exe 1.01.00, 0x140A19290 (while the match runs) with 0x140A17E50 and 0x140A6CE10; asked by 0x140A179C0 once a frame, before the players act, when nobody
// has played the ball in the frame before. What playing it does to the ownership (0x140A18810) is told where that happens.
// fidelity: the rules equal the original's function (contact_check.py possession). Not ported: an opponent who is on his way to the ball and will be there 0.2 s earlier
// (that comes from where everybody expects to meet the ball, which the decisions work out); skill moves in their step 26; restarts and scenes.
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

// The newest touch, if the ball only met a body, a leg that tackles or an obstacle (kinds 9 to 14 of MoveMatch::touch_kind) and was not played.
struct BallHit {
  bool mere = true;                          // kind 13: any part of a body that did not try to
  bool by_owner = false, by_mate = false;    // whom it met
  bool owner_before = false;                 // the touch before it was the owner's
  int32_t since = 0;                         // frames
  float change = 0;                          // BallControl::touch_change
  Vec3 way;                                  // velocity of the ball now, metres per second
  Vec3 ball_soon;                            // where it is in 0.2 s
  Vec3 place;                                // of the player it met
  float facing = 0;
};

struct BallOwner {
  int32_t action = 2, frame = 0, touch = 0;  // frame of his clip, and of the touch the action is about; 0: none
  bool lets_go = false;                      // a kick that was broken off
  int32_t gait = 0;                          // MoveNeighbour::gait
  float facing = 0, way = 0;                 // way: that his action goes
  Vec3 place, step;                          // step: metres of the last frame
  Vec3 ball, ball_next;                      // now, and in the next frame
  bool touched_last = true;                  // he was the last to touch the ball
  const BallRival* beside = nullptr;         // the opponent nearest to him
  const BallRival* at_ball = nullptr;        // the opponent nearest to the ball
  const BallHit* hit = nullptr;
};
bool loses_ball(const BallOwner& owner, float rate);

// The log of the touches and of who had the ball (0x140A179C0), and the side that has it (0x1404FE9C0), once a frame after that.
void remember_ball(MatchState& state, const MoveMatch& match);
// For the frame that has just begun (begin_frame); remembers it, too.
void settle_possession(MatchState& state, const MoveMatch& match, const PlayerSetting& setting);

}  // namespace pes::match
