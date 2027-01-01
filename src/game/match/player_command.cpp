#include "match/player_command.h"

#include <algorithm>
#include <cmath>

#include "match/ball_contacts.h"
#include "match/pitch_math.h"
#include "math/angle.h"

namespace pes::match {
namespace {
constexpr float kStickMoves = 0.1f, kSecondStickMoves = 0.3f, kFullPace = 0.7f;
constexpr float kReach = 5.0f;         // metres to the target of a command
constexpr float kSameTarget = 0.0375f;  // the way is laid anew when the target has moved further than this
constexpr int32_t kGoesOn = 4;         // frames after the stick is let go
constexpr float kAtRest = 1.1920929e-07f;

struct Pace {
  int32_t speed = 0;
  float kmh = 0;
};

// 0x140519550
Pace pace_of(const PlayerCommand& command) {
  switch (command.kind) {
    case CommandKind::none:
    case CommandKind::stops:
    case CommandKind::stops_ahead:
    case CommandKind::stops_to_goal:
    case CommandKind::second_stick: return {};
    case CommandKind::sprint:
    case CommandKind::sprint_watching:
    case CommandKind::dribble_sprint: return {4, 28.0f};
    case CommandKind::dribble:
    case CommandKind::dribble_steady: return {3, 16.0f};
    default: return command.share() >= kFullPace ? Pace{3, 16.0f} : Pace{2, 11.0f};
  }
}

int32_t action_of(CommandKind kind) {
  switch (kind) {
    case CommandKind::walk_watching:
    case CommandKind::jog_watching:
    case CommandKind::run_watching:
    case CommandKind::sprint_watching: return 3;
    case CommandKind::stops:
    case CommandKind::stops_ahead:
    case CommandKind::stops_to_goal:
    case CommandKind::dribble:
    case CommandKind::dribble_sprint: return 4;
    case CommandKind::dribble_steady: return 5;
    default: return 2;
  }
}

// 0x140A76020
int32_t speed_class(float kmh) { return kmh > 22.0f ? 4 : kmh > 13.5f ? 3 : kmh > 8.0f ? 2 : kmh > 0.05f ? 1 : 0; }
// 0x142106110: without the ball he runs faster.
Pace unhindered(Pace p) {
  p.kmh = p.kmh <= 16.0f ? p.kmh * 1.125f : (p.kmh - 16.0f) * 1.25f + 16.0f;
  return {speed_class(p.kmh), p.kmh};
}
}  // namespace

PlayerCommand stop_command_from(const PadHistory& held, bool turns, float rate, int32_t& faces_ahead) {
  constexpr int32_t kHeldFor = 8, kRestsFor = 4;   // frames
  constexpr float kPressedTwice = 18.0f;           // the same, 60 in a second
  const auto rests = [&](int32_t ago) { return held.ago(ago).sticks[0].strength <= kAtRest && held.ago(ago).sticks[1].strength <= kAtRest; };
  const auto throughout = [](int32_t frames, const auto& was) {
    for (int32_t ago = 0; ago < frames; ++ago)
      if (!was(ago)) return false;
    return true;
  };
  if (!held.ago(0).holds(Pad::sprint)) return faces_ahead = false, PlayerCommand{};
  if (!rests(0)) return {};
  if (held.pressed_twice(Pad::sprint, frames_of(kPressedTwice, rate) + 1)) faces_ahead = true;
  if (!throughout(kHeldFor, [&](int32_t ago) { return held.ago(ago).holds(Pad::sprint); }) || !throughout(kRestsFor, rests)) return {.kind = CommandKind::stops};
  if (!turns) return {};
  return {.kind = faces_ahead ? CommandKind::stops_ahead : CommandKind::stops_to_goal};
}

PlayerCommand command_from(const Pad& pad, bool side_has_ball, CommandMemory& memory) {
  if ((memory.with_ball != 0) != side_has_ball) memory.with_ball = side_has_ball, memory.stick = 0, memory.second_only = false;
  const bool moves = pad.sticks[0].strength >= kStickMoves, starts = moves && memory.strength_before[0] < kStickMoves;
  const bool second = side_has_ball && !pad.holds(Pad::steady) && !pad.holds(Pad::modifier) && pad.sticks[1].strength >= kSecondStickMoves;
  const bool flick = second && memory.strength_before[1] < kSecondStickMoves;
  memory.strength_before = {pad.sticks[0].strength, pad.sticks[1].strength};
  if (memory.stick == 3) memory.stick = 0, memory.second_only = false;
  if (memory.stick == 0) {
    if (moves || second) memory.stick = 1, memory.second_only = second && !starts;
  } else if (memory.stick == 1 && !moves && !second) {
    memory.stick = 3;
  } else {
    memory.stick = moves || second ? 2 : 3;
    if (moves && (starts || !second)) memory.second_only = false;
    else if (second && !moves) memory.second_only = true;
  }
  if (flick) memory.stick = 1, memory.second_only = true;
  if (memory.stick == 0 || memory.stick == 3 || (side_has_ball && memory.stick == 1 && !flick)) return {};

  const Stick& stick = pad.sticks[memory.second_only ? 1 : 0];
  PlayerCommand command{.degrees = static_cast<int32_t>(stick.direction) & 0x1FF, .strength = static_cast<int32_t>(stick.strength * 127.0f) & 0x7F};
  if (!side_has_ball) {
    command.kind = pad.holds(Pad::sprint) ? CommandKind::sprint : pad.holds(Pad::steady) ? CommandKind::jog_watching : CommandKind::run;
  } else {
    command.kind = memory.second_only ? CommandKind::dribble_steady : pad.holds(Pad::sprint) ? CommandKind::dribble_sprint : CommandKind::dribble;
    command.close = !pad.holds(Pad::modifier) && pad.holds(Pad::close);
    if (flick && memory.second_only) command.flags = 1;
  }
  return command;
}

Vec3 kept_out_of_goals(const Vec3& from, const Vec3& to, const PitchMeasures& pitch) {
  constexpr float kRadius = 5.0f, kBehind = 4.5f, kBeyond = 1.5f, kStraightAt = 30.0f, kAside = 90.0f, kHeadOn = 0.25f;
  const float x = pitch.goal.line, z = pitch.goal.half_width;
  Vec3 post;
  float nearest = 1000.0f;
  for (const Vec3& p : {Vec3{x, 0, z}, Vec3{x, 0, -z}, Vec3{-x, 0, z}, Vec3{-x, 0, -z}})
    if (const float d = level(from, p); d < nearest) nearest = d, post = p;

  // A circle behind the nearest post: he runs past it on its edge, stops there if he heads for its middle, and does not go further in.
  Vec3 end = to;
  const Vec3 middle{(post.x < 0.0f ? -1.0f : 1.0f) * kBehind + post.x, post.y, post.z};
  const float length = level(from, to), away = level(from, middle);
  if (length + kRadius > away) {
    const float to_middle = direction(from, middle), way = direction(from, to);
    const float off = math::turn(to_middle, way), side = off < 0.0f ? -1.0f : 1.0f;
    const auto along = [&](float heading, float metres) { end = from, go(end, math::wrapped_degrees(heading), metres); };
    if (away >= kRadius) {
      Vec3 edge = from;
      if (away > kRadius) {
        const float at_middle = math::rough_atan2(std::sqrt(away * away - kRadius * kRadius), kRadius) * kDegrees;
        edge = middle, go(edge, math::wrapped_degrees(direction(middle, from) - at_middle), kRadius);
      }
      const float half = std::fabs(math::turn(to_middle, direction(from, edge)));   // of the angle under which he sees the circle
      if (half * kHeadOn > std::fabs(off)) {
        const Crossing at = crossing(from, to, middle, kRadius);
        if (const float share = std::min(at.first, at.second); share >= 0.0f && share < 1.0f) along(way, length * share);
      } else if (half > std::fabs(off)) {
        along(to_middle + side * half, length);
      }
    } else if (std::fabs(off) < kStraightAt) {
      end = from;
    } else if (std::fabs(off) < kAside) {
      along(to_middle + side * kAside, length);
    }
  }
  end.x = std::max(std::min(end.x, x + kBeyond), -x - kBeyond);
  end.z = std::max(std::min(end.z, pitch.half_width + kBeyond), -pitch.half_width - kBeyond);
  return end;
}

PlayerOrder order_from(const PlayerCommand& command, const Commanded& player, CommandMemory& memory) {
  const bool as_before = command.kicks() || command.kind == CommandKind::keep || command.tricks();   // until he can do it
  Pace pace = as_before ? Pace{} : pace_of(command);
  if (!player.with_ball) pace = unhindered(pace);
  if (as_before) {
    if (!player.with_ball && memory.action > 3) memory.action = 2;
  } else if (pace.speed == 0) {
    if (memory.has_way && (player.with_ball || ++memory.late > kGoesOn)) memory.has_way = false, memory.late = 0;
  } else {
    Vec3 target = player.place;
    go(target, math::wrapped_degrees(static_cast<float>(command.degrees)), kReach);
    if (player.pitch) target = kept_out_of_goals(player.place, target, *player.pitch);
    if (!memory.has_way || level(memory.target, target) > kSameTarget) memory.target = target, memory.late = 0;
    memory.has_way = true, memory.speed = pace.speed, memory.kmh = pace.kmh;
  }
  if (!as_before) memory.action = action_of(command.kind);
  PlayerOrder order{.action = memory.action, .close = command.close != 0};
  MoveOrder& move = order.move;
  move.kind = command.stops() ? static_cast<int32_t>(command.kind) - static_cast<int32_t>(CommandKind::stops) + 8 : player.with_ball ? 3 : 2;   // 0x1426468F0
  move.look_at = player.in_view;
  move.look_elsewhere = order.action == 3 || order.action == 5;
  if (player.with_ball) move.style = 7;   // otherwise style_at()
  move.target = memory.has_way ? memory.target : player.place;
  if (memory.has_way) move.speed = memory.speed, move.kmh = memory.kmh;
  if (!as_before) order.stick_way = pace.speed != 0 ? math::wrapped_degrees(static_cast<float>(command.degrees)) : -1.0f;
  return order;
}

void face_while_stopping(PlayerOrder& asked, CommandKind kind, bool with_ball, const PlayerMovement& motion, float side, float to_goal, const BallPath& ball) {
  constexpr float kAhead = 10.0f, kToGoal = 20.0f, kAside = 20.0f, kAcross = 50.0f;
  if (kind == CommandKind::stops) return;
  Vec3& at = asked.move.look_at;
  at = motion.position, asked.move.look_elsewhere = true;
  if (kind == CommandKind::stops_ahead) return asked.looks = 1, go(at, motion.facing, kAhead);
  asked.looks = 2;
  if (!with_ball) return void(at = ball.point(10).position);
  const float attack = side > 0.0f ? 90.0f : 270.0f, off = math::turn(attack, to_goal);
  go(at, std::fabs(off) > kAcross ? math::wrapped_degrees(attack + std::copysign(90.0f, off)) : std::fabs(off) > kAside ? to_goal : attack, kToGoal);
}

bool goes_on_waiting(const WaitingOwner& player, const BallPath& ball, float rate) {
  constexpr float kHigh = 0.6f, kNear = 1.0f, kSlowBall = 10.0f, kMoves = 0.69444442f, kAside = 20.0f, kInItsWay = 0.8f;
  if (player.in_skill_move) return false;
  if (player.slows_down && level(player.step, {}) >= kMoves / rate && angle(math::direction_degrees(player.step), player.facing) > kAside) return false;
  const Vec3& now = ball.point(0).position;
  const bool rises = now.y > kHigh || ball.point(10).position.y > kHigh || ball.point(20).position.y > kHigh;
  if (rises && player.from_ball <= kNear && level(ball.velocity, {}) * 3.6f < kSlowBall && player.height >= now.y) return false;
  if (player.on_way) return true;
  // The ball rolls towards him.
  const Vec3 from_ball = math::turned(player.place - now, -math::direction_degrees(ball.velocity));
  return !(std::fabs(from_ball.x) < kInItsWay && from_ball.z > 0.0f && from_ball.z < level(ball.point(static_cast<int>(rate)).position, now));
}

void ask_to_go_on(PlayerOrder& order, const Vec3& place, float way, bool hurries, const PitchMeasures& pitch) {
  const Pace pace = hurries ? Pace{4, 28.0f} : Pace{3, 16.0f};
  order.action = 4, order.close = false, order.stick_way.reset();
  order.move.look_elsewhere = false, order.move.speed = pace.speed, order.move.kmh = pace.kmh;
  order.move.target = place;
  go(order.move.target, way, kReach);
  order.move.target = kept_out_of_goals(place, order.move.target, pitch);
}

// 0x14094F790
Watches watches_ball(const Watcher& p) {
  constexpr float kFarOn = 25.0f, kFollows = 60.0f, kBack = 67.5f, kInBetween = 45.0f, kUpThePitch = 105.0f, kAcross = 115.0f;
  if (level_squared(p.ball, p.next_play) > kFarOn && angle(direction(p.place, p.next_play), direction(p.ball, p.ball_soon)) < kFollows) return Watches::no;   // he runs after it
  const Vec3& from = p.owned ? p.ball : p.next_play;
  const float home = direction(from, {-p.side * p.goal_line, 0.0f, 0.0f}), off = angle(home, direction(p.place, p.target));
  if (off < kBack && angle(home, direction(from, p.place)) < kInBetween) return Watches::yes;
  if (off > kUpThePitch && level_squared(p.place, p.next_play) <= p.near * p.near) return Watches::yes;
  return off < kAcross ? Watches::unsettled : Watches::no;
}

int32_t style_at(float squared_to_ball, int32_t before, bool deep, bool pressed) {
  if (pressed && squared_to_ball < 25.0f) return 0;
  const float more = deep ? 25.0f : 0.0f;
  return squared_to_ball > (before >= 3 ? 49.0f : 81.0f) + more ? 3 : squared_to_ball > (before >= 2 ? 16.0f : 36.0f) + more ? 2 : 1;
}

}  // namespace pes::match
