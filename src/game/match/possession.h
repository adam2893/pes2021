// When the owner of the ball loses it without anybody playing it: it has got away from him, an opponent is nearer, his kick has not met it, or it has hit a body.
// Source: PES2021.exe 1.01.00, 0x140A19290 (while the match runs) with 0x140A17E50 and 0x140A6CE10; asked by 0x140A179C0 once a frame, before the players act, when nobody
// has played the ball in the frame before. What playing it does to the ownership (0x140A18810) is told where that happens.
// fidelity: the rules equal the original's function (contact_check.py possession). Not ported: restarts and scenes.
// side_with_ball() equals the original's (possession_side_check.py), but for the seconds after a restart and a trap that lets the ball by (kind 4, not ported).
#pragma once

#include <span>

#include "match/match_state.h"
#include "match/player_frame.h"

namespace pes::match {

// An opponent of the owner.
struct BallRival {
  Vec3 place;
  float facing = 0;
  int32_t action = 2;
};

// An opponent who goes for the ball: he presses, or he runs to where he means to meet it.
struct BallComer {
  Vec3 place, meets;                         // now, and where he means to meet it (BallPlan)
  float facing = 0;
  int32_t frames = 0;                        // until then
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
  int32_t skill = 0, ends = 0;               // number of his skill move (SkillAction::number), and frames of its clip
  int32_t gait = 0;                          // MoveNeighbour::gait
  float facing = 0, way = 0;                 // way: that his action goes
  Vec3 place, step;                          // step: metres of the last frame
  Vec3 ball, ball_next;                      // now, and in the next frame
  bool touched_last = true;                  // he was the last to touch the ball
  float far_squared = 0;                     // of his distance from the ball, as the match keeps it
  const BallRival* beside = nullptr;         // the opponent nearest to him
  const BallRival* at_ball = nullptr;        // the opponent nearest to the ball
  const BallHit* hit = nullptr;
  int32_t frames = 0;                        // until he can have it himself (BallPlan)
  std::span<const BallComer> comers;
};
bool loses_ball(const BallOwner& owner, float rate);

// A ball that nobody has, and the two who decide which side it counts for.
struct FreeBall {
  struct Man {
    int32_t player = kNoPlayer;
    float frames = 0;                        // until he can have it
    Vec3 place;
  };
  int32_t side = 2;                          // that it counted for so far, 2: not settled yet
  int32_t since = 0, touch_kind = 0, touch_side = 2;   // the last touch: frames ago, MoveMatch::touch_kind, whose
  bool cross = false, bounced = false;       // it was a cross; the ball has come down since
  float peak = 0;                            // height of its flight
  Vec3 place, velocity, next_place;          // now, and where it is played next
  Man next;                                  // who everybody expects to play it next
  float next_squared = 0, way_to_next = 0;   // his distance from the ball, squared, and the direction from it to him, as the match keeps them
  bool plays_it = false;                     // he traps or kicks it already
  bool keeps_goal = false;
  float attack_side = 1;                     // of his side, 1 or -1
  Man first;                                 // of the other side at the ball
};
int32_t side_with_ball(const FreeBall& ball, float rate);   // 0x1404FE9C0 with 0x1404F4BE0, while the match runs

// The log of the touches and of who had the ball (0x140A179C0), once a frame after that.
void remember_ball(MatchState& state, const MoveMatch& match);
// For the frame that has just begun (begin_frame); remembers it, too.
void settle_possession(MatchState& state, const MoveMatch& match, const PlayerSetting& setting);
// A goalkeeper has it, in his hands. 0x140A53F90
bool keeper_holds_ball(const BallControl& control, const MoveMatch& match);
// The side that the ball counts for, after it is known who is expected to have it next (look_ahead).
void settle_side(MatchState& state, const MoveMatch& match);

}  // namespace pes::match
