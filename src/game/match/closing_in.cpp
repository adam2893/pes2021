#include "match/closing_in.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/pitch_lines.h"
#include "match/pitch_math.h"
#include "match/player_frame.h"
#include "math/ramp.h"

namespace pes::match {
using math::ramp_down;
using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

namespace {
constexpr int32_t kStands = 1, kReceives = 7;   // kinds of gait; number of a task
constexpr float kFar = 50.0f;                   // metres along a line

float sign_of(float v) { return v < 0.0f ? -1.0f : 1.0f; }

// 0 up to `from`, 1 between `full` and `until`, 0 from `to` on. 0x1405C6560
float hill(float v, float from, float full, float until, float to) {
  if (from >= v || v >= to) return 0.0f;
  if (v >= full && until >= v) return 1.0f;
  return full > v ? (v - from) / (full - from) : (v - to) / (until - to);
}
}  // namespace

// Past the first part of a movement that takes him on: `share` of the way to its touch.
bool ClosingIn::on_his_way(float share_above, float share_below) const {
  return runs_on(other.action) && other.touch != 0 && static_cast<float>(other.frame) > static_cast<float>(other.touch) * share_above / share_below;
}
float ClosingIn::his_way() const {
  constexpr float kTurns = 10.0f;
  if (other.gait != kStands && std::fabs(turn(other.facing, other.action_way)) > kTurns && other.touch != 0 && static_cast<float>(other.frame) > static_cast<float>(other.touch) * 0.25f)
    return other.action_way;
  return other.facing;
}

// 0x140639100
Vec3 ClosingIn::where_ball_goes() const {
  if (s.owned) return where_held_ball_goes();
  const Vec3 soon = ball(static_cast<int32_t>(s.rate * 0.1f + 0.5f));
  return level_squared(soon, s.next_play) <= level_squared(soon, s.meets_ball) ? s.next_play : s.meets_ball;
}
Vec3 ClosingIn::where_held_ball_goes() const {
  float share = ramp_up(level(ball(), place), 4.0f, 8.0f) * 0.3f + 0.3f;
  if (other.pace == 4) share += 0.2f;
  float way = s.ball_way;
  if (runs_on(other.action) && other.touch != 0 && static_cast<float>(other.frame) > static_cast<float>(other.touch) * 0.4f) way = his_way();
  const float step = length(s.ball.velocity) / s.rate;
  const uint32_t frames = static_cast<uint32_t>(s.rate * share + 0.5f);
  Vec3 out = ball();
  go(out, wrapped_degrees(way), step * static_cast<float>(frames));
  return out;
}

float ClosingIn::beside(Vec3& target, float kept_side, bool delays) const {
  const float ahead = static_cast<float>(sixth());
  const Vec3 soon = plus(place, ahead, own.step), his_soon = plus(his, ahead, other.step);
  float chase = 0;   // he comes from behind the ball's holder, who is about to get past him
  bool chases = false;
  if (const float his_far = level(his_soon, target);
      std::fabs(turn(direction(soon, his_soon), direction(soon, target))) < 80.0f && 4.0f > his_far && level(soon, target) > his_far && side() * soon.x > side() * target.x)
    chases = true, chase = hill(his_far, 1.0f, 2.0f, 4.0f, 5.0f);

  const PitchMeasures& pitch = s.pitch;
  const bool goes_back = s.owned && std::fabs(turn(s.ball_way, attack_way())) < 70.0f;   // the ball goes away from the goal of the presser
  if (!chases) {
    if (other.gait == kStands || other.action == 16 || other.action == 10 || s.plays_next || own.work == kReceives) return 0.0f;
    if (!goes_back && !delays) {
      const bool before_goal = pitch.penalty_area_half_width > std::fabs(s.next_play.z);
      const float line = s.owned ? (before_goal ? pitch.penalty_mark_x : pitch.goal_area_x) : (before_goal ? pitch.penalty_area_x : pitch.goal_area_x);
      if (-line > side() * (s.owned ? his_soon.x : s.next_play.x)) return 0.0f;
    }
  }

  // The line along which the opponent goes, and a place on it that he will reach soon.
  const float to_him = direction(place, his), his_goes = on_his_way(7.0f, 10.0f) ? his_way() : other.way;
  const float his_step = length(other.expected);
  const auto frames = [&](float seconds) { return static_cast<float>(static_cast<uint32_t>(s.rate * seconds + 0.5f)); };
  Vec3 behind = his, along = his, lead = his;
  go(behind, wrapped_degrees(his_goes + 180.0f), kFar);
  if (s.owned) {
    const float from_ball = level(his, ball()), at_feet = ramp_down(from_ball, 0.7f, 1.5f);
    go(lead, wrapped_degrees(his_goes), (frames(0.3f) * at_feet + frames(0.4f)) * his_step);
  }
  go(along, wrapped_degrees(his_goes), kFar);
  if (const std::optional<Vec3> foot = foot_on(along, behind, place)) {
    const float off = level(place, *foot), share = s.owned ? ramp_up(off, 2.0f, 10.0f) : ramp_up(off, 0.0f, 2.0f);
    go(lead, wrapped_degrees(his_goes), frames(3.0f) * his_step * share);
  }
  const std::optional<Vec3> foot = foot_on(lead, behind, place);
  if (!foot) return 0.0f;
  const float off_line = level(place, *foot);

  const float apart = ramp_up(level(place, his), 0.5f, 3.0f), from_ball = level(place, ball(sixth())), near_ball = delays ? hill(from_ball, 0.0f, 3.0f, 5.0f, 10.0f) : hill(from_ball, 1.0f, 3.0f, 5.0f, 6.0f), way = direction(place, target);
  const float share = std::max(ramp_down(std::fabs(turn(way, to_him)), 20.0f, 45.0f) * apart, apart * near_ball);
  if (share == 0.0f) return 0.0f;

  const float to_lead = direction(place, lead);
  float side_of_him = kept_side != 0.0f ? kept_side : sign_of(turn(direction(place, behind), to_lead));
  if (!s.steered && goes_back && std::fabs(turn(to_him, attack_way())) < 60.0f && from_ball < 2.0f && sign_of(turn(way, s.ball_way)) != side_of_him) side_of_him *= -1.0f;
  const float his_kmh = ramp_up(kmh_from(speed(other), s.rate), 10.0f, 25.0f);
  const float own_slow = delays ? 0.0f : ramp_down(kmh_from(math::table_sine(std::fabs(turn(way, own.way)) + 90.0f, 1.0f) * speed(own), s.rate), 10.0f, 25.0f);
  const float forward = ramp_up(side() * s.next_play.x, -pitch.goal.line - 4.0f, 2.0f - pitch.penalty_area_x);
  float metres = (ramp_up(level(place, target), 2.0f, 5.0f) * own_slow * 3.0f + (ramp_up(off_line, 1.5f, 15.0f) * 5.0f + his_kmh)) * forward + 0.5f;
  if (chases) metres += chase * 0.8f;
  Vec3 moved = target;
  go(moved, wrapped_degrees(side_of_him * 90.0f + way), metres * share);

  if (side() * moved.x > side() * target.x + 1.0f && !goes_back) return 0.0f;
  if (sign_of(turn(to_him, to_lead)) != sign_of(turn(to_him, direction(place, moved)))) return 0.0f;
  if (goes_back || chases || (s.next_play.x == target.x && s.next_play.y == target.y && s.next_play.z == target.z)) {
    target = moved;
  } else {   // as far from the next play as that, but in the direction of the plain target
    const float far = level(s.next_play, moved), there = direction(s.next_play, target);
    target = s.next_play;
    go(target, wrapped_degrees(there), far);
  }
  if (std::fabs(target.x) > pitch.goal.line) target.x = (target.x >= 0.0f ? 1.0f : -1.0f) * pitch.goal.line;
  if (std::fabs(target.z) > pitch.half_width) target.z = (target.z >= 0.0f ? 1.0f : -1.0f) * pitch.half_width;
  return side_of_him;
}

}  // namespace pes::match
