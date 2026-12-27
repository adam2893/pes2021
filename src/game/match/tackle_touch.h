// The ball after a standing tackle has met it: where the movement sends it and how fast, or how the player keeps it.
// Source: PES2021.exe 1.01.00, 0x14078B860. fidelity: exact against the original function run in the emulation oracle.
#pragma once

#include <array>
#include <optional>

#include "match/pitch_math.h"
#include "match/pitch_measures.h"

namespace pes::anim {
struct AnimationData;
}

namespace pes::match {

// Whom the ball is taken from.
struct TackleVictim {
  Vec3 place;
  float way = 0;                 // as MoveNeighbour::way
  std::array<Vec3, 2> feet;
};

struct TackleTouchSituation {
  const anim::AnimationData& animation;
  const PitchMeasures& pitch;
  int32_t clip = 0;
  bool mirrored = false;
  float body = 1.0f, rate = 54.0f;
  Vec3 place;
  float facing = 0, way = 0;     // where he faces now, and the way the tackle goes
  float facing_at_start = 0;
  Vec3 step_at_start;            // metres in the frame before the tackle began
  float own_goal = -1.0f;        // the side of x where his own goal is: -1 or 1
  Vec3 ball, ball_next;          // now and in the next frame
  std::optional<TackleVictim> victim;
};

struct TackleTouch {
  Vec3 velocity;                 // metres in a frame
  // Instead of the velocity: he keeps the ball, which goes to a place in so many frames.
  struct Kept { Vec3 to; int32_t frames = 0; };
  std::optional<Kept> kept;
};

TackleTouch touch_by_tackle(const TackleTouchSituation& situation);

}  // namespace pes::match
