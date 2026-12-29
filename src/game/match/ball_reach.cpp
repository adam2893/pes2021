#include "match/ball_reach.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {
using math::table_sine;
using math::turned;

Vec3 metres(const anim::Point& p) { return {p.x * 0.01f, p.y * 0.01f, p.z * 0.01f}; }
Vec3 sided(Vec3 v, bool mirrored) {
  if (mirrored) v.x *= -1.0f;
  return v;
}
float held(float v, float least, float most) { return v > most ? most : least > v ? least : v; }

}  // namespace

float clip_stride(float body) { return body <= 1.0833f ? std::max(0.9166f, body) : 1.0833f; }

Vec3 ball_from_body(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body) {
  const anim::Touch t = animation.info.touches.at(clip, static_cast<size_t>(touch));
  const Vec3 ball = metres(t.ball), way = metres(t.way);
  return sided({(ball.x - way.x) * body, (ball.y - way.y) * body, (ball.z - way.z) * body}, mirrored);
}

Vec3 ball_from_start(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body) {
  const Vec3 ball = metres(animation.info.touches.at(clip, static_cast<size_t>(touch)).ball);
  const float stride = clip_stride(body);
  return sided({ball.x * stride, body * ball.y, ball.z * stride}, mirrored);
}

Vec3 step_at_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float play_speed, float body, float rate) {
  const Vec3 step = metres(animation.info.touches.at(clip, static_cast<size_t>(touch)).way_step);
  return scaled(sided(scaled(scaled(step, 30.0f / rate), clip_stride(body)), mirrored), play_speed);
}

Vec3 first_step(const anim::AnimationData& animation, int32_t clip, bool mirrored, float play_speed, float body, float rate) {
  const Vec3 step = metres(animation.info.ends.at(clip).way_at_first_frame);
  return scaled(sided(scaled(scaled(step, 30.0f / rate), clip_stride(body)), mirrored), play_speed);
}

Vec3 clip_way(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body) {
  return sided(scaled(metres(animation.info.touches.at(clip, static_cast<size_t>(touch)).way), clip_stride(body)), mirrored);
}

Vec3 whole_way(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body) {
  return scaled(sided(metres(animation.info.ends.at(clip).way_at_blend_out), mirrored), clip_stride(body));
}

Vec3 way_to_exit(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body) {
  if (animation.info.cancels.of(clip).empty()) return whole_way(animation, clip, mirrored, body);
  return scaled(sided(metres(animation.info.cancels.at(clip).way), mirrored), clip_stride(body));
}

namespace {
Vec3 way_from_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body, const anim::Point& until) {
  const auto touches = animation.info.touches.of(clip);
  if (touches.empty()) return {};
  return sided(scaled(metres(until) - metres(touches.back().way), clip_stride(body)), mirrored);
}
}  // namespace

Vec3 way_after_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body) {
  return way_from_touch(animation, clip, mirrored, body, animation.info.ends.at(clip).way_at_blend_out);
}

Vec3 way_to_let_go(const anim::AnimationData& animation, int32_t clip, bool mirrored, float body) {
  const auto cancels = animation.info.cancels.of(clip);
  return way_from_touch(animation, clip, mirrored, body, cancels.empty() ? animation.info.ends.at(clip).way_at_blend_out : cancels.front().way);
}

Vec3 way_to_next_touch(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, float body) {
  const auto ball = [&](int32_t n) { return metres(animation.info.touches.at(clip, static_cast<size_t>(n)).ball); };
  return sided(scaled(ball(touch + 1) - ball(touch), clip_stride(body)), mirrored);
}

// Where the clip takes him until the touch, with the crossfade from what he does now.
Vec3 place_by_clip(const BallReach& w, const ReachStart& from, const anim::AnimationData& animation) {
  const anim::Touch touch = animation.info.touches.at(w.clip, static_cast<size_t>(w.touch));
  const Vec3 way = clip_way(animation, w.clip, w.mirrored, w.touch, from.body);
  const int32_t whole = anim::match_frames(touch.frame, w.play_speed, from.rate);
  int32_t skipped = whole - w.frames;
  skipped = skipped <= whole ? std::max(skipped, 0) : whole;
  Vec3 on = way;
  if (skipped) on = scaled(on, static_cast<float>(whole - skipped) / static_cast<float>(whole));
  return place_by_way(on, w, from, animation);
}

Vec3 place_by_way(const Vec3& way, const BallReach& w, const ReachStart& from, const anim::AnimationData& animation) {
  const Vec3 first = first_step(animation, w.clip, w.mirrored, w.play_speed, from.body, from.rate);
  const Vec3 on = turned(way, math::wrapped_degrees(from.facing + (w.turns_at_once ? w.turn : w.turn * 0.5f)));   // or evenly on the way
  Vec3 begins = turned(first, from.facing);
  if (w.turns_at_once) begins = turned(begins, math::wrapped_degrees(w.turn));
  const float half = from.rate * w.fade * 0.5f;
  return {(from.step.x - begins.x) * half + (on.x + from.position.x), 0.0f, (from.step.z - begins.z) * half + (on.z + from.position.z)};
}

Vec3 place_at_speed(const ReachStart& from, float kmh, int32_t steps) {
  const float speed = per_frame(kmh, from.rate), way = math::direction_degrees(from.step);
  const float along = table_sine(way + 90.0f, 1.0f), across = table_sine(way, 1.0f), half = static_cast<float>(steps) * 0.5f;
  return {(speed * across + along * 0.0f + from.step.x) * half + from.position.x, 0.0f, (speed * along - across * 0.0f + from.step.z) * half + from.position.z};
}
Vec3 place_for_ball(const anim::AnimationData& animation, int32_t clip, bool mirrored, int32_t touch, const ReachStart& from, float facing, const Vec3& at) {
  const Vec3 ball = ball_from_body(animation, clip, mirrored, touch, from.body);
  const float along = table_sine(facing + 90.0f, 1.0f), across = table_sine(facing, 1.0f);
  return {at.x - (ball.z * across + ball.x * along), 0.0f, at.z - (ball.z * along - across * ball.x)};
}

ReachResult reach_ball(const BallReach& w, const ReachStart& from, const anim::AnimationData& animation) {
  ReachResult r;
  if (w.frames == 0) return r;
  const float back = math::wrapped_degrees(w.turn * -1.0f);
  const float unturned = math::wrapped_degrees((w.along_way ? math::direction_degrees(from.step) : from.facing) * -1.0f);
  const auto own = [&](const Vec3& v) {
    const Vec3 seen = turned(v, unturned);
    return w.turns_at_once ? turned(seen, back) : seen;
  };
  Vec3 end, need;
  if (w.places) {
    end = w.places->end, need = w.places->need;
  } else {
    if (!w.steady_kmh) {
      end = place_by_clip(w, from, animation);
      if (w.drift) end = plus(end, static_cast<float>(w.frames + 1), *w.drift);
    } else {
      end = place_at_speed(from, *w.steady_kmh, w.frames + 1);
      if (w.clip_share != 0) end = plus(scaled(place_by_clip(w, from, animation), w.clip_share), 1.0f - w.clip_share, end);
    }
    need = place_for_ball(animation, w.clip, w.mirrored, w.touch, from, math::wrapped_degrees(from.facing + w.turn), w.ball);
  }
  if (w.margins) {
    const Vec3 off = own(need - end);
    const float x = held(off.x, -w.margins->left, w.margins->right), z = held(off.z, -w.margins->behind, w.margins->ahead);
    Vec3 less{x, 0.0f, z};
    if (w.along_way) {
      less = turned(less, math::direction_degrees(from.step));
    } else {
      const float c = table_sine(from.facing + 90.0f, 1.0f), s = table_sine(from.facing, 1.0f);
      less = {s * z + c * x, 0.0f, c * z - s * x};
      if (w.turns_at_once) less = turned(less, math::wrapped_degrees(w.turn));
    }
    need = {need.x - less.x, 0.0f, need.z - less.z};
  }
  const Vec3 wanted_place = need;
  if (w.ball_before && w.ball_before->y >= 0.0f) {
    const Vec3 other = place_for_ball(animation, w.clip, w.mirrored, w.touch, from, math::wrapped_degrees(from.facing + w.turn), *w.ball_before);
    const float x = other.x - need.x, z = other.z - need.z, whole = z * z + x * x;  // 0x140A91120: the point of the line between the two that is nearest to him
    const float share = whole < 0.00000011920929f ? 0.0f : ((x * end.x + z * end.z) - (x * need.x + z * need.z)) / whole;
    if (share >= 1.0f) need = other;
    else if (share > 0.0f) need = {x * share + need.x, 0.0f, z * share + need.z};
  }

  // The change of speed that takes, in his own axes, against the speed he has.
  const float steps = static_cast<float>(w.frames + 1), kmh = kmh_from(1.0f, from.rate);
  const Vec3 change = own({(need.x - end.x) / steps, 0.0f, (need.z - end.z) / steps});
  const Vec3 now = own(from.step);
  const float side_change = change.x * kmh;
  float side = side_change, ahead = change.z * kmh;
  float most_side, most_ahead;
  if (std::fabs(now.x) >= 0.000001f) {
    if ((now.x + change.x) * now.x >= 0.0f) most_side = std::fabs(now.x + change.x) <= std::fabs(now.x) ? w.sideways_slower : now.x >= 0.0f ? w.to_right : w.to_left;
    else most_side = now.x >= 0.0f ? w.to_left : w.to_right;
  } else {
    most_side = change.x <= 0.0f ? w.to_left : w.to_right;
  }
  r.reaches = true;
  Vec3 slack{(change.x > 0.0f ? w.slack.right : w.slack.left) / steps * kmh, 0.0f, (change.z > 0.0f ? w.slack.ahead : w.slack.behind) / steps * kmh};
  if (w.slack.to_ball != 0) slack = turned({0.0f, 0.0f, w.slack.to_ball / steps * kmh}, wrapped_sum(direction(wanted_place, w.ball), math::wrapped_degrees(from.facing * -1.0f)));
  const auto beyond = [](float v, float most) { return v - (v < 0.0f ? -1.0f : 1.0f) * most; };
  Vec3 hidden;
  if (!(std::fabs(side) <= std::fabs(slack.x) + most_side + 0.001f)) {
    r.reaches = false, r.reason = 3;
    side = held(side, -most_side, most_side);
  } else if (std::fabs(side) > most_side + 0.001f) {
    hidden.x = beyond(side, most_side);
  }
  bool forwards;
  int32_t kind = 0;  // 0 faster, 1 backwards, 2 slower
  if (std::fabs(now.z) < 0.000001f) {
    forwards = !(change.z <= 0.0f);
  } else if ((now.z + change.z) * now.z < 0.0f) {
    forwards = now.z <= 0.0f;
  } else if (std::fabs(now.z + change.z) > std::fabs(now.z)) {
    forwards = !(now.z <= 0.0f);
  } else {
    forwards = false, kind = 2;
  }
  if (kind != 2) kind = forwards ? 0 : 1;
  most_ahead = kind == 2 ? w.slower : kind == 0 ? w.faster : w.backwards;
  r.change = {side_change, 0.0f, ahead};
  if (!(std::fabs(ahead) <= std::fabs(slack.z) + most_ahead + 0.001f)) {
    r.reason = (r.reaches ? 4 : 10) + kind;
    r.reaches = false;
    ahead = held(ahead, -most_ahead, most_ahead);
  } else if (std::fabs(ahead) > most_ahead + 0.001f) {
    hidden.z = beyond(ahead, most_ahead);
  }
  r.change = r.change - hidden;
  Vec3 off;
  if (hidden.x != 0 || hidden.z != 0) off = scaled(turned(hidden, from.facing), steps / kmh);
  if (r.reaches) {
    r.place = {need.x - off.x, 0.0f, need.z - off.z};
  } else {
    const Vec3 on = turned({side, 0.0f, ahead}, from.facing);
    const float length = per_frame(1.0f, from.rate) * steps;
    r.place = {length * on.x + end.x - off.x, 0.0f, length * on.z + end.z - off.z};
  }
  return r;
}

}  // namespace pes::match
