#include "match/slide_touch.h"

#include "anim/animation_data.h"
#include "match/pitch_math.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr float kKeptAhead = 0.4f;   // metres
constexpr float kRise = 0.03f;       // metres in a frame

// `aside`: degrees from where he faces.
struct Send { float aside = 0, kmh = 0; bool real_kick_only = true; };

Send send_of(const SlideTouchSituation& s) {
  const float side = s.mirrored ? 1.0f : -1.0f;
  switch (s.clip) {
    case 3209: case 3210: case 4070: return {side * -157.5f, 8.0f};
    case 3212: return {side * 22.5f, 18.0f, false};
    case 3213: case 3215: return {side * 157.5f, 8.0f};
    case 3214: return {side * -45.0f, 7.0f};
    case 4073: return {side * -135.0f, 8.0f};
    default: return {0.0f, 18.0f + 10.0f * (1.0f - math::ramp_up(angle(s.facing, s.ball_way), 22.5f, 67.5f)), false};   // harder the way it already goes
  }
}

}  // namespace

SlideTouch touch_by_slide(const SlideTouchSituation& s) {
  if (s.keeps_ball) {
    const auto frames = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, s.rate); };
    Vec3 to = s.ball;
    go(to, s.goal_way, kKeptAhead);
    return {.kept = TackleTouch::Kept{to, frames(s.animation.info.cancels.at(s.clip, 0).frame) - frames(s.animation.info.touches.at(s.clip).frame)}};
  }
  const Send send = send_of(s);
  Vec3 velocity{0.0f, kRise, 0.0f};
  go(velocity, math::wrapped_degrees(s.facing + send.aside), send.kmh * 1000.0f / (s.rate * 3600.0f));
  return {.velocity = velocity, .real_kick_only = send.real_kick_only};
}

}  // namespace pes::match
