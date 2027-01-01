#include "match/tackle_touch.h"

#include <algorithm>
#include <cmath>

#include "anim/animation_data.h"
#include "match/ball_reach.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::direction_degrees;
using math::turn;
using math::turned;
using math::wrapped_degrees;

constexpr int32_t kKeepsBall = 3277;
constexpr float kLineAhead = 100.0f;  // metres

// The ball leaves at `aside` degrees from the way of the tackle with a speed of its own, km/h, which his run and the reach of the movement raise.
struct Send {
  float aside = 0, base = 15.5f;
  Vec3 shape{0.0f, 0.3f, 1.0f};
  bool by_facing = false;        // from where he faces, not from the way of the tackle
  bool looks_around = false;     // keeps it from his own goal and from the victim
};

Send send_of(const TackleTouchSituation& s) {
  const float side = s.mirrored ? 1.0f : -1.0f;
  switch (s.clip) {
    case 3270: case 3272: case 3276: case 3280: case 3284: case 3285: case 3288: return {.aside = side * 22.5f, .base = 11.5f};
    case 3290: return {.aside = side * -22.5f, .base = 28.0f};
    case 3295: return {.aside = side * 90.0f, .looks_around = true};
    case 3309: return {.base = 7.0f};
    case 3310: return {.base = 3.0f};
    case 3311: return {.aside = side * 5.625f, .base = 14.0f, .shape = {0.0f, 0.1f, 1.0f}};
    case 3313: return {.base = 12.0f};
    case 3314: return {.aside = side * -11.25f, .base = 0.0f, .shape = {0.0f, 0.1f, 3.0f}};
    case 79: return {.aside = turn(s.facing, direction_degrees(s.ball_next - s.ball)) < 0.0f ? 45.0f : -45.0f, .by_facing = true, .looks_around = true};
    default: return {.looks_around = true};
  }
}

// Whether a place lies in the triangle, seen from above; its edges count. 0x140A901E0
bool inside(const Vec3& at, const Vec3& a, const Vec3& b, const Vec3& c) {
  const float side = (b.x - a.x) * (at.z - a.z) - (at.x - a.x) * (b.z - a.z);
  return ((c.x - b.x) * (at.z - b.z) - (c.z - b.z) * (at.x - b.x)) * side >= 0.0f && ((at.z - c.z) * (a.x - c.x) - (at.x - c.x) * (a.z - c.z)) * side >= 0.0f;
}

// Near his own goal the ball is played out over a line. From these places it is turned towards `way`, by `most` degrees at most; from..to is the line.
struct Danger {
  Vec3 from, to;
  float way = 0, most = 30.0f;
};

std::optional<Danger> danger_at(const Vec3& ball, const Vec3& place, float own_goal, float goes, const PitchMeasures& pitch) {
  const float side = 0.0f > place.z ? -1.0f : 1.0f, line = own_goal * pitch.goal.line;
  const Vec3 corner{line, 0.0f, side * pitch.half_width};
  if (const Vec3 middle{0.0f, 0.0f, side * pitch.half_width}; inside(ball, middle, corner, {line, 0.0f, side * pitch.penalty_area_half_width}))
    return Danger{middle, corner, 0.0f > side ? 180.0f : 0.0f};
  if (const Vec3 post{line, 0.0f, side * pitch.goal.half_width}; inside(ball, corner, post, {(pitch.penalty_area_x + pitch.goal.line) * 0.5f * own_goal, 0.0f, side * pitch.goal.half_width}))
    return Danger{corner, post, own_goal > 0.0f ? 90.0f : 270.0f};
  const float area = own_goal * pitch.goal_area_half_width;
  const Vec3 one{line, 0.0f, area}, other{line, 0.0f, -area};
  if (!inside(ball, one, other, {own_goal * pitch.penalty_mark_x, 0.0f, 0.0f})) return std::nullopt;
  const float to_one = direction(ball, one), to_other = direction(ball, other);
  if (goes > to_one && to_other > goes) return Danger{one, other, wrapped_degrees(direction(ball, {line, 0.0f, 0.0f}) > goes ? to_one : to_other), 45.0f};
  return Danger{one, other, goes};
}

// Whether the way a..b crosses c..d. 0x140A90D80
bool crosses(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  const auto beside = [&](const Vec3& at) { return (at.z - a.z) * (a.x - b.x) + (a.x - at.x) * (a.z - b.z); };
  const auto across = [&](const Vec3& at) { return (c.x - at.x) * (c.z - d.z) + (at.z - c.z) * (c.x - d.x); };
  return beside(d) * beside(c) < 0.0f && across(b) * across(a) < 0.0f && std::fabs((b.x - a.x) * (d.z - c.z) - (d.x - c.x) * (b.z - a.z)) >= 0.00000011920929f;
}

// 1 with the ball far from his body at the touch, 0 with it at half a metre.
float stretched(const TackleTouchSituation& s) {
  if (s.animation.info.touches.of(s.clip).empty()) return 0.0f;
  const Vec3 ball = ball_from_body(s.animation, s.clip, s.mirrored, 0, s.body);
  const float metres = std::sqrt(ball.z * ball.z + ball.x * ball.x);
  return !(metres > 0.5f) ? 0.0f : metres < 1.0f ? (metres - 0.5f) + (metres - 0.5f) : 1.0f;
}

TackleTouch::Kept keep(const TackleTouchSituation& s) {
  const anim::MotionInfo& info = s.animation.info;
  const auto frames = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, s.rate); };
  const int32_t touch = frames(info.touches.at(s.clip).frame), free = frames(info.cancels.at(s.clip, 0).frame) - touch, over = frames(info.ends.at(s.clip).blend_out) - touch;
  const Vec3 way = turned(way_after_touch(s.animation, s.clip, s.mirrored, s.body), s.facing_at_start);
  const float share = static_cast<float>(free) / static_cast<float>(over) * 0.25f + 0.75f;
  return {{way.x * share + s.ball.x, way.y * share + s.ball.y, way.z * share + s.ball.z}, free};
}

}  // namespace

TackleTouch touch_by_tackle(const TackleTouchSituation& s) {
  if (s.clip == kKeepsBall) return {.kept = keep(s)};
  const Send send = send_of(s);
  Vec3 to = turned(send.shape, send.aside == 0.0f && !send.by_facing ? s.way : wrapped_degrees(wrapped_degrees(send.by_facing ? s.facing : s.way) + send.aside));
  float gain = 5.0f;
  if (send.looks_around && s.victim) {
    const TackleVictim& victim = *s.victim;
    const auto from_middle = [](const Vec3& at) { return at.z * at.z + at.x * at.x; };
    const bool to_own_goal = std::fabs(turn(s.own_goal > 0.0f ? 90.0f : 270.0f, s.way)) < 90.0f && from_middle(victim.place) > from_middle(s.place);
    const std::optional<Danger> danger = to_own_goal ? danger_at(s.ball_next, s.place, s.own_goal, direction_degrees(to), s.pitch) : std::nullopt;
    if (danger) {
      const float off = turn(direction_degrees(to), danger->way);
      to = turned(to, off > danger->most ? danger->most : std::max(-danger->most, off));
      Vec3 end = s.ball_next;
      go(end, direction_degrees(to), kLineAhead);
      if (crosses(danger->from, danger->to, s.ball_next, end)) gain = 15.0f;
    } else if (angle(s.way, victim.way) > 90.0f) {
      if (inside(s.ball_next, s.place, victim.feet[0], victim.feet[1])) {
        const Vec3 &a = victim.feet[0], &b = victim.feet[1];
        to = math::unit({(a.x + b.x) * 0.5f - s.ball_next.x, (b.y + a.y) * 0.5f - s.ball_next.y, (b.z + a.z) * 0.5f - s.ball_next.z});
      } else if (const float off = turn(direction(s.place, victim.place), direction_degrees(to)); 30.0f > std::fabs(off)) {
        to = turned(to, (0.0f > off ? -1.0f : 1.0f) * 30.0f - off);
      }
    }
  }
  // The original turns the step by his facing instead of back by it: only a run along the pitch's x or z counts in full. Kept as it is.
  const float run = kmh_from(turned(s.step_at_start, s.facing_at_start).z, s.rate);
  const float kmh = (stretched(s) + math::ramp_up(run, 5.0f, 28.0f)) * gain + send.base;
  const float speed = kmh * 1000.0f / (s.rate * 3600.0f);
  return {.velocity = {to.x * speed, to.y * speed, to.z * speed}};
}

}  // namespace pes::match
