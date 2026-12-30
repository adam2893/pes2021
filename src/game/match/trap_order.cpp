#include "match/trap_order.h"

#include <algorithm>
#include <cmath>

#include "match/pitch_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kDribbleFeint = 18;     // action
constexpr int32_t kAhead = 20;            // 60ths of a second: the ball he judges by
constexpr float kTargetAway = 5.0f;       // metres
constexpr float kOutside = 1.5f;          // metres that he looks ahead at the lines, which count from 1 m inside

bool of_pass(int32_t touch_kind) { return in(touch_kind, 1, 3) || touch_kind == 16; }
bool moves(int32_t action) { return action == 0 || in(action, 2, 6); }  // the flags 9 of 0x1426484F0

// Seconds after the last touch in which nobody takes the ball.
float waits(const LooseBall& b) {
  const MoveMatch& match = b.around.match;
  const TrapConstants::Waiting& c = b.constants.waiting;
  const bool pass = of_pass(match.touch_kind);
  const float quick = math::ramp_up(static_cast<float>(b.ball_winning), 40.0f, 99.0f), less = quick * quick * 0.1f;
  float wait = c.after_mate;
  if (!pass || team_of(match.touch_player) != team_of(b.around.player)) wait = 0.1f - less + c.after_others;
  if (match.touch_kind == 5 || (match.touch_kind == 3 && b.around.ball.peak_height > 0.75f)) wait = 0.1f - less + (3.6f * level(b.around.ball.velocity, {}) > 80.0f ? c.after_fast_shot : c.after_shot);
  return pass && match.touch_player == b.around.player ? wait * 3.0f : wait;
}

// 0x1409FBCE0
bool is_rebound(const LooseBall& b) {
  const MoveMatch& match = b.around.match;
  const TrapConstants::Rebound& c = b.constants.rebound;
  if (c.applies == 0 || match.touch_player == b.around.player || in(match.touch_kind, 6, 7)) return false;
  if (c.passes_too == 0 && of_pass(match.touch_kind) && team_of(match.touch_player) == team_of(b.around.player)) return false;
  return static_cast<float>(match.frame - match.touch_frame) <= match.rate * c.seconds && level_squared(b.around.ball.velocity, {}) >= 14.062502f;
}

// A mate's shot on its way into the goal is left alone.
bool is_on_goal(const LooseBall& b) {
  const MoveSituation& s = b.around;
  if (s.match.touch_kind != 5 || team_of(s.match.touch_player) != team_of(s.player)) return false;
  const Vec3 ball = s.ball.point(0).position;
  const PitchMeasures& pitch = s.match.pitch;
  const float x = s.attack_side * pitch.goal.line, one = direction(ball, {x, 0, pitch.goal.half_width}), other = direction(ball, {x, 0, -pitch.goal.half_width});
  const float between = math::turn(one, other), middle = math::wrapped_degrees(one + between * 0.5f);
  return angle(s.match.ball_way, middle) < std::fabs(between) + 30.0f && 3.6f * level(s.ball.velocity, {}) >= 35.0f;
}
}  // namespace

bool may_take_ball(const LooseBall& b) {
  const MoveSituation& s = b.around;
  if (on_pitch(s.match.ball_owner) || s.action == kDribbleFeint || (is_open_play_kick(s.action) && b.frames_to_touch >= 0)) return false;
  if (level_squared(b.motion.position, s.ball.point(0).position) > 100.0f) return false;
  if (team_of(s.player) == 0 && !b.nearest_of_team) return false;   // the original compares his team with that of the owner, who counts as one of the first team when there is none
  return s.match.frame - s.match.touch_frame >= static_cast<int32_t>(s.match.rate * waits(b)) && !is_on_goal(b);
}

TrapOrder trap_order(const LooseBall& b) {
  const MoveSituation& s = b.around;
  const PlayerMovement& p = b.motion;
  TrapOrder order{.undecided = true};
  Vec3 target = p.position;
  go(target, p.facing, 1.0f);
  const int32_t asked = b.asked.action;
  if (moves(asked)) {
    const bool keeps = b.command.kind == CommandKind::keep, steady = b.command.kind == CommandKind::dribble_steady;
    const bool stands = keeps || (b.command.kind == CommandKind::none && asked == 2);
    const int32_t speed = b.asked.move.speed;
    if (steady) {
      const bool low = s.ball.point(frames_of(kAhead, s.match.rate)).position.y < 0.5f;
      const bool before_touch = s.action == 7 && b.frames_to_touch >= 0;
      order.pace_after = (before_touch ? s.ball.point(b.frames_to_touch).position.y < 0.5f : low) ? speed : 0;
    } else {
      order.pace_after = keeps ? b.way_speed : in(speed, 1, 2) ? 3 : speed;
    }
    target = p.position;
    const bool on_way = speed != 0;
    if (stands || (steady && order.pace_after == 0)) {
      go(target, p.facing, kTargetAway);
      order.settled = steady;
    } else if (on_way) {
      go(target, math::wrapped_degrees(static_cast<float>(b.command.degrees)), kTargetAway);
    } else {
      target = b.asked.move.target;
    }
    order.aimed = on_way && !stands;
    const float aim = direction(p.position, target);
    if (keeps) target = p.position, go(target, math::wrapped_degrees(static_cast<float>(b.command.degrees)), kTargetAway);
    // Back the way the ball goes, with the line behind him: he stops it.
    if (angle(s.match.ball_way, aim) < 25.0f && angle(p.facing, aim) > 135.0f) {
      Vec3 there = p.position;
      go(there, aim, kOutside);
      if (std::fabs(there.x) >= s.match.pitch.goal.line - 1.0f || std::fabs(there.z) >= s.match.pitch.half_width - 1.0f) order.pace_after = 0;
    }
  }
  if (b.command.kind == CommandKind::stops_to_goal && !b.asked.kick) target = {s.attack_side * s.match.pitch.goal.line, 0, 0}, order.pace_after = 0, order.settled = true, order.aimed = false;
  if (is_rebound(b)) {
    if (angle(p.facing, direction(p.position, target)) > b.constants.rebound.degrees) order.pace_after = 0;
    else if (order.pace_after == 4) order.pace_after = 3;
  }
  if (target.x == p.position.x && target.z == p.position.z) {
    order.aim = p.facing, order.keeps = order.pace_after == 0 && !order.settled;
  } else {
    order.aim = direction(p.position, target);
  }
  return order;
}

}  // namespace pes::match
