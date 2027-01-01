// The movement with which a goalkeeper bends down for a ball that lies still or rolls slowly, and whether it takes him there.
// Source: PES2021.exe 1.01.00, 0x140744850 (action 69, PickupBall; also asked by the decision through 0x140744760).
// fidelity: exact against the original function run in the emulation oracle, with made-up players and balls (ball_pick_up_check.py).
#pragma once

#include <cstdint>

#include "anim/animation_data.h"
#include "match/ball_path.h"

namespace pes::match {

constexpr int32_t kPicksUp = 69;             // PlayerAction::kind
constexpr float kPickUpSpeed = 1.1f;         // how fast its clips play

struct PickUpSituation {
  const anim::AnimationData& animation;
  const BallPath& ball;
  Vec3 place, step;                          // his; the step the mean of his last two frames
  float facing = 0, body = 1.0f;             // height / 180 cm
  bool left_footed = false;
  int32_t others_time = 0;                   // frames until the first of the others is at the ball
  float rate = 54.0f;
};

struct PickUp {
  enum class Refusal : int32_t { none = 0, too_far = 1, too_near = 2, too_high = 8, others_first = 16 };
  int32_t clip = -1;
  bool mirrored = false;
  int32_t touch = 0;                         // frames until he has it
  float way = 0;                             // where he turns to
  Vec3 place, meets;                         // where he stands then, and where the ball is
  Refusal refusal = Refusal::none;
};
PickUp choose_pick_up(const PickUpSituation& s);

}  // namespace pes::match
