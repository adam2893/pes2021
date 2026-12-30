#include "match/keeper_ready.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/player_move_rules.h"

namespace pes::match {
namespace {


// The one with the ball or who gets it next; one of his own side does not count, then it is the opponent nearest to the ball.
int32_t who_shoots(const MatchBoard& b, int32_t player) {
  if (is_player(b.owner)) return b.owner;
  if (is_player(b.next) && side_of(b.next) != side_of(player)) return b.next;
  const Vec3& ball = b.ball.point(0).position;
  const auto opponents = b.opponents_of(player);
  const auto nearest = std::ranges::min_element(opponents, {}, [&](const BoardPlayer& o) { return level_squared(o.place, ball); });
  return static_cast<int32_t>(nearest - opponents.begin()) + 11 * (1 - side_of(player));
}

int32_t frames_left(const MatchBoard& b, int32_t player) {
  const auto rate = static_cast<int32_t>(b.rate);
  const BoardPlayer& o = b.players[static_cast<size_t>(who_shoots(b, player))];
  if (o.touch != 0) return static_cast<uint8_t>(o.touch - o.played + rate / 10);
  const float far = level(b.players[static_cast<size_t>(player)].place, b.ball.point(0).position);
  return (far > 10.0f ? std::clamp(static_cast<int32_t>(far - 10.0f) + 12, 12, 27) : 12) * rate / 48;
}

}  // namespace

std::optional<ReadyOrder> get_ready(const MatchBoard& b, int32_t player, float attack_side, ReadyMemory& memory) {
  const BoardPlayer& he = b.players[static_cast<size_t>(player)];
  const Vec3& ball = b.ball.point(0).position;
  ReadyOrder out{.frames = 20};
  if (memory.begun == 0) {
    out.frames = frames_left(b, player);
    memory = {.begun = true, .looks_at = angle(direction(he.place, ball), direction(he.place, b.next_place)) >= 60.0f ? ball : b.next_place};
  }
  // Half a metre on along his way, but not back to his goal: then to the ball.
  const Vec3 own_goal{-attack_side * b.pitch.goal.line, 0.0f, 0.0f};
  const float home = math::wrapped_degrees(direction(own_goal, he.place) + 180.0f), aims = direction(he.place, he.aim);
  out.looks_at = memory.looks_at, out.target = he.place;
  go(out.target, math::wrapped_degrees(std::fabs(turn_between(home, aims)) >= 30.0f ? aims : math::wrapped_degrees(direction(ball, he.place) + 180.0f)), std::min(0.5f, level(he.place, he.aim)));
  if (he.action == kGetsReady) memory.moves = true;
  if (memory.moves != 0 && he.action != kGetsReady) return {};
  return out;
}

}  // namespace pes::match
