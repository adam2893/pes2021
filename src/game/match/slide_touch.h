// The ball after a sliding tackle has met it: where the movement sends it and how fast, or how the player keeps it.
// Source: PES2021.exe 1.01.00, 0x1407860C0. fidelity: exact against the original function run in the emulation oracle.
#pragma once

#include <optional>

#include "match/tackle_touch.h"

namespace pes::match {

struct SlideTouchSituation {
  const anim::AnimationData& animation;
  int32_t clip = 0;
  bool mirrored = false, keeps_ball = false;
  float facing = 0;     // where he faces now
  float goal_way = 0;   // and will when the slide is over
  float ball_way = 0;   // direction of the ball's flight
  Vec3 ball;            // now
  float rate = 54.0f;
};

struct SlideTouch {
  Vec3 velocity;                 // metres in a frame
  bool real_kick_only = false;   // KickRecord::contact
  std::optional<TackleTouch::Kept> kept;   // instead of the velocity
};

SlideTouch touch_by_slide(const SlideTouchSituation& situation);

}  // namespace pes::match
