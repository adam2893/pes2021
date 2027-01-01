// Where a player slides to when his user asks for it: to the ball where the movement will meet it, to the way an opponent is about to play it, or across the line of a kick.
// Source: PES2021.exe 1.01.00, 0x140973570 with 0x1405BEBD0 and 0x140787850, 0x1440D78D0 (whether he comes out of it with the ball), 0x140A50E00 (whether an opponent is at the ball).
// fidelity: exact against the original functions run in the emulation oracle, with made-up situations.
#pragma once

#include <cstdint>

#include "match/ball_path.h"
#include "match/pitch_math.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

// Somebody who has the ball or is nearest to it, as the match published him.
struct SlideOpponent {
  int32_t action = 2, frame = 0, touch = 0;  // touch: frame of the touch his action is about; 0: none
  float asked_way = 0, goal_way = 0;         // the way his action was asked for, negative: none; and the way it goes (MoveNeighbour::action_way)
  Vec3 place, step;                          // step: metres in the last frame
};

// Whether an opponent, who owns the ball or is his team's nearest, really is at it: he goes for it, or is as near to it as the one who asks. work: PlayerData +1488
bool is_at_ball(const SlideOpponent& him, const Vec3& own_place, int32_t work, const BallPath& ball, float rate);

// Where a movement that takes some time meets the ball: on its way, or where an opponent is about to send it.
struct MeetingPlace {
  Vec3 at;
  bool elsewhere = false;                       // he plays it away before
};
struct MeetingView {
  const BallPath& ball;
  float ball_way = 0;                           // direction of its flight
  bool ball_moves = true;
  const SlideOpponent* opponent = nullptr;      // the opponent who owns the ball, or is_at_ball()
  float touch_seen = 0;                         // TackleConstants
};
MeetingPlace meeting_with_ball(const MeetingView& view, int32_t frames);

struct SlideAimSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  float ball_way = 0;                           // direction of its flight
  float from_ball = 0;                          // KeptDistances::from_ball, his own
  bool ball_moves = true;
  const SlideOpponent* opponent = nullptr;      // the opponent who owns the ball, or is_at_ball()
  const SlideOpponent* player = nullptr;        // who owns it, or else the opponents' nearest when they had it last
  bool nobody = false;                          // no opponent is_at_ball()
  Vec3 place, target;                           // his own, and the next point of his way
  bool moves = true;                            // he moves with a way to go (action 2)
  bool runs = false;                            // at SlideConstants::runs_from or faster to his front
  uint8_t ball_winning = 40;                    // ability 30 (name probable)
  float own_goal_way = 270.0f;                  // the direction in which his own goal is: 270 or 90
  float touch_seen = 0;                         // TackleConstants
  float rate = 54.0f;
};
struct SlideAim {
  Vec3 place;
  bool keeps_ball = false;                      // action 12
};
SlideAim aim_slide(const SlideAimSituation& situation);

float slide_play_speed(uint8_t ball_winning);

}  // namespace pes::match
