#include "match/player_step_on.h"

#include <cmath>

#include "match/body_height.h"
#include "math/ramp.h"

namespace pes::match {
using math::ramp_up;

BodyOrder::Glide carried_on(const PlayerMovement& motion, float rate) {
  const Vec3 step = motion.position - motion.position_before;
  return {.to = motion.position + step, .frames = 1, .first = step, .last = step, .slide = frames_of(6, rate), .drag = 0.9f, .settle = frames_of(6, rate)};
}

std::optional<float> StepOn::begin(BodyOrder& body, float fade, float speed) const {
  const ClipTimes clip(motion, around, motion.clip);
  const int32_t stride = clip.info.follows.at(motion.clip).stride;
  if (stride < 2 || stride > 4) return {};
  Vec3 target = next.target;
  const Vec3 ball = clip.ball_in(clip.frames(20));
  float near = 1.5f;
  if (!by_user && level(motion.position, ball) < (around.kept.nearest(around.player > 10) == around.player ? 5.0f : 1.5f)) {
    target = ball;
    if (level(motion.position, clip.ball_in(clip.frames(60))) > 1.5f) near = 0.75f;
  }
  bool to_ball = false;
  if (next.look_elsewhere && !next.steers_back && next.speed != 4 && std::fabs(turn_between(direction(motion.position, target), direction(motion.position, ball))) > 67.5f)
    to_ball = true, target = ball;
  const int32_t row = (near > level(motion.position, target) || to_ball ? 2325 : 2328) + stride - 2;
  const float way = direction(motion.position, target);
  const anim::ClipChoices& choices = around.animation.choices;
  const anim::Choice chosen = choices.at(row, closest_column(choices, row, math::turn(motion.facing, way)));
  body.clip = ClipStart{.clip = chosen.clip, .mirrored = chosen.mirrored, .fade = fade, .speed = speed};
  body.glide = carried_on(motion, clip.rate());
  return way;
}

StepOn::End StepOn::go_on(BodyOrder& body) const {
  const ClipTimes clip(motion, around, motion.clip);
  const auto short_steps = [&] { return one_of(motion.clip, {2981, 2982, 2983, 2987, 2988, 2989, 2993, 2994, 2995}); };  // 0x1406DEE50
  const int32_t now = clip.played();
  if (now >= clip.blend_out()) return {true, short_steps() ? 0 : 3};
  const Vec3& target = next.target;
  const float off = math::turn(motion.facing, direction(motion.position, target)), wide = std::fabs(off);
  const float most = ramp_up(level(motion.position, target), 1.0f, 3.0f) * 45.0f + 67.5f;
  if (!clip.info.turns.of(motion.clip).empty()) {
    const int32_t from = clip.turn_from(), to = clip.turn_to();
    const float by = clip.turn_angle();
    if (comes_past(from + 1, clip_seconds, clip_speed, clip.rate())) {
      const float rest = math::turn(motion.facing, motion.way);
      body.spin = {.to = motion.way, .frames = to - from, .long_way = std::fabs(by) > 90.0f && !same_side(by, rest) && std::fabs(rest) > 90.0f};
    }
    if (now >= to && wide > 2.8125f && most > wide) body.facing = motion.facing + limited(off, -180.0f / clip.rate(), 180.0f / clip.rate());
  }
  const auto cancels = clip.cancels();
  const bool stopped = around.match.phase != 1;
  if (cancels == 0 || now < clip.cancel_frame(stopped && cancels > 1 ? 1 : 0)) return {};
  const bool low = around.head.y <= around.height / 180.0f * kBodyHeights[6];
  if (stopped && low) return {};
  if (level_squared(target, {}) > 0.0f && level_squared(target, motion.position) > 0.0f && short_steps()) return {true, 0};
  const bool looks_away = next.look_elsewhere && !next.steers_back && std::fabs(math::turn(motion.facing, direction(motion.position, next.look_at))) > 45.0f && !low;
  return {wide >= most || looks_away, {}};
}

}  // namespace pes::match
