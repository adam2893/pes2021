#include "match/player_command.h"

namespace pes::match {
namespace {
constexpr float kStickMoves = 0.1f, kSecondStickMoves = 0.3f, kFullPace = 0.7f;
constexpr float kReach = 5.0f;         // metres to the target of a command
constexpr float kSameTarget = 0.0375f;  // the way is laid anew when the target has moved further than this
constexpr int32_t kGoesOn = 4;         // frames after the stick is let go

struct Pace {
  int32_t speed = 0;
  float kmh = 0;
};

// 0x140519550
Pace pace_of(const PlayerCommand& command) {
  switch (command.kind) {
    case CommandKind::none:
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

PlayerCommand command_from(const Pad& pad, bool with_ball, CommandMemory& memory) {
  if ((memory.with_ball != 0) != with_ball) memory.with_ball = with_ball, memory.stick = 0, memory.second_only = false;
  const bool moves = pad.sticks[0].strength >= kStickMoves, starts = moves && memory.strength_before[0] < kStickMoves;
  const bool second = with_ball && !pad.holds(Pad::steady) && !pad.holds(Pad::modifier) && pad.sticks[1].strength >= kSecondStickMoves;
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
  if (memory.stick == 0 || memory.stick == 3 || (with_ball && memory.stick == 1 && !flick)) return {};

  const Stick& stick = pad.sticks[memory.second_only ? 1 : 0];
  PlayerCommand command{.degrees = static_cast<int32_t>(stick.direction) & 0x1FF, .strength = static_cast<int32_t>(stick.strength * 127.0f) & 0x7F};
  if (!with_ball) {
    command.kind = pad.holds(Pad::sprint) ? CommandKind::sprint : pad.holds(Pad::steady) ? CommandKind::jog_watching : CommandKind::run;
  } else {
    command.kind = memory.second_only ? CommandKind::dribble_steady : pad.holds(Pad::sprint) ? CommandKind::dribble_sprint : CommandKind::dribble;
    command.close = !pad.holds(Pad::modifier) && pad.holds(Pad::close);
  }
  return command;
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
    if (!memory.has_way || level(memory.target, target) > kSameTarget) memory.target = target, memory.late = 0;
    memory.has_way = true, memory.speed = pace.speed, memory.kmh = pace.kmh;
  }
  if (!as_before) memory.action = action_of(command.kind);
  PlayerOrder order{.action = memory.action, .close = command.close != 0};
  MoveOrder& move = order.move;
  move.kind = player.with_ball ? 3 : 2;
  move.look_at = player.ball;
  move.look_elsewhere = order.action == 3 || order.action == 5;
  move.style = player.with_ball ? 7 : player.style;
  move.target = memory.has_way ? memory.target : player.place;
  if (memory.has_way) move.speed = memory.speed, move.kmh = memory.kmh;
  return order;
}

bool goes_on_waiting(const WaitingOwner& player, const BallPath& ball, float rate) {
  constexpr float kHigh = 0.6f, kNear = 1.0f, kSlowBall = 10.0f, kMoves = 0.69444442f, kAside = 20.0f, kInItsWay = 0.8f;
  if (player.in_skill_move) return false;
  if (player.slows_down && level(player.step, {}) >= kMoves / rate && angle(math::direction_degrees(player.step), player.facing) > kAside) return false;
  const Vec3& now = ball.point(0).position;
  const bool rises = now.y > kHigh || ball.point(10).position.y > kHigh || ball.point(20).position.y > kHigh;
  if (rises && level(player.place, now) <= kNear && level(ball.velocity, {}) * 3.6f < kSlowBall && player.height >= now.y) return false;
  if (player.on_way) return true;
  // The ball rolls towards him.
  const Vec3 from_ball = math::turned(player.place - now, -math::direction_degrees(ball.velocity));
  return !(std::fabs(from_ball.x) < kInItsWay && from_ball.z > 0.0f && from_ball.z < level(ball.point(static_cast<int>(rate)).position, now));
}

void ask_to_go_on(PlayerOrder& order, const Vec3& place, float way) {
  constexpr int32_t kRuns = 3;
  constexpr float kRunningKmh = 16.0f;
  order.action = 4, order.close = false, order.manner = 2;
  order.move.look_elsewhere = false, order.move.speed = kRuns, order.move.kmh = kRunningKmh;
  order.move.target = place;
  go(order.move.target, way, kReach);
}

int32_t style_at(float squared_to_ball, int32_t before) {
  if (squared_to_ball <= (before >= 2 ? 16.0f : 36.0f)) return 1;
  return squared_to_ball > (before >= 3 ? 49.0f : 81.0f) ? 3 : 2;
}

}  // namespace pes::match
