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
  return nearest_to_ball(b, 1 - side_of(player))[0];
}

int32_t frames_left(const MatchBoard& b, int32_t player) {
  const auto rate = static_cast<int32_t>(b.rate);
  const BoardPlayer& o = b.players[static_cast<size_t>(who_shoots(b, player))];
  if (o.touch != 0) return static_cast<uint8_t>(o.touch - o.played + rate / 10);
  const float far = level(b.players[static_cast<size_t>(player)].place, b.ball.point(0).position);
  return (far > 10.0f ? std::clamp(static_cast<int32_t>(far - 10.0f) + 12, 12, 27) : 12) * rate / 48;
}

}  // namespace

std::optional<ReadyOrder> get_ready(const MatchBoard& b, int32_t player, float attack_side, const PenaltyGuess& guess, ReadyMemory& memory) {
  const BoardPlayer& he = b.players[static_cast<size_t>(player)];
  if (b.penalty_to_come()) {
    constexpr int32_t kTakesPenalty = 54;
    memory.begun = true;
    if (is_player(b.restart.taker) && b.players[static_cast<size_t>(b.restart.taker)].action == kTakesPenalty) {
      const BoardPlayer& taker = b.players[static_cast<size_t>(b.restart.taker)];
      const auto rate = static_cast<int32_t>(b.rate);
      ReadyOrder out{.target = he.place, .frames = 20 * rate / 48};
      out.stands = taker.touch == 0 || (taker.touch >= taker.played && taker.touch - taker.played > 14 * rate / 48);
      if (!out.stands && guess.towards.y > -0.5f) go(out.target, direction(he.place, guess.towards), 1.0f);
      return out;
    }
  }
  const Vec3& ball = b.ball.point(0).position;
  ReadyOrder out{.frames = 20};
  if (memory.begun == 0) {
    out.frames = frames_left(b, player);
    memory = {.begun = true, .looks_at = angle(direction(he.place, ball), direction(he.place, b.next_place)) >= 60.0f ? ball : b.next_place};
  }
  // Half a metre on along his way, but not back to his goal: then to the ball.
  const float home = b.kept.to_goal(player, -attack_side), aims = direction(he.place, he.aim);
  out.looks_at = memory.looks_at, out.target = he.place;
  go(out.target, math::wrapped_degrees(std::fabs(turn_between(home, aims)) >= 30.0f ? aims : b.kept.to_ball(player)), std::min(0.5f, level(he.place, he.aim)));
  if (he.action == kGetsReady) memory.moves = true;
  if (memory.moves != 0 && he.action != kGetsReady) return {};
  return out;
}

}  // namespace pes::match
