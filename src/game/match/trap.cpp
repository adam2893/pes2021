// Whether a player takes the ball that comes to him: nobody else is about to, and there is a movement for it.
#include <algorithm>
#include <cmath>

#include "match/body_height.h"
#include "match/trap_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
bool second_team(int32_t player) { return player > 10 && player < 22; }
}  // namespace

bool TrapRules::lost_by_others() const {
  const MoveMatch& match = s.match;
  return (match.ball_owner < 0 || match.ball_owner > 21) && one_of(match.touch_kind, {1, 2, 3, 16}) && second_team(match.touch_player) != second_team(s.player);
}

bool TrapRules::other_plays_ball() const {
  const bool in_time = s.kmh >= 13.5f || !lost_by_others();
  const int32_t soon = frames(20.0f, 1.0f);
  bool plays = false;
  for (int32_t n = 0; n < 22; ++n) {
    if (n == s.player) continue;
    const MoveNeighbour& he = s.players[static_cast<size_t>(n)];
    const TrapView::Other& o = view.others[static_cast<size_t>(n)];
    // Meant are the opponents; for a player of the second team it is everybody.
    const bool too_late = in_time && o.frame < 4 && (second_team(n) || second_team(s.player));
    if (he.action == 7) {
      if (too_late || (o.touch > soon && o.frame < soon)) plays = false;
      else if (level(he.position, p.position) < 1.0f && o.touch > o.frame) plays = true;
    } else if (he.action >= 8 && he.action <= 10) {
      if (o.touch > o.frame && o.touch - o.frame < 10 && !o.blocked) plays = true;
      if (too_late) plays = false;
    }
  }
  return plays;
}

bool TrapRules::owner_is_nearer() const {
  const int32_t owner = s.match.ball_owner;
  if (owner < 0 || owner > 21 || owner == s.player) return false;
  const auto& his = view.others[static_cast<size_t>(owner)].feet;
  const Vec3 ball = ball_at(0);
  const auto middle = [](const Vec3& a, const Vec3& b) { return Vec3{(a.x + b.x) * 0.5f, 0.0f, (a.z + b.z) * 0.5f}; };
  if (level_squared(ball, middle(his[0], his[1])) > level_squared(ball, middle(s.left_foot, s.right_foot))) return false;
  const auto from_ball = [&](int32_t n) { return direction(ball, s.players[static_cast<size_t>(n)].position); };
  if (angle(from_ball(owner), from_ball(s.player)) > 90.0f) return false;
  // One of his own feet lies between the other's, seen from the ball.
  const auto across = [&](const Vec3& a, const Vec3& b) { return (a.x - ball.x) * (b.z - ball.z) - (a.z - ball.z) * (b.x - ball.x); };
  return std::ranges::any_of(std::array{s.right_foot, s.left_foot}, [&](const Vec3& own) { return across(own, his[0]) * across(own, his[1]) < 0.0f; });
}

bool TrapRules::other_reaches_first(int32_t match_frames) const {
  const auto place_after = [](const MoveNeighbour& n) { return n.step + n.position; };
  const MoveNeighbour& self = s.players[static_cast<size_t>(s.player)];
  const Vec3 start = place_after(self), ball = ball_at(match_frames), after = ball_at(match_frames + 1);
  const float way = direction(start, ball);
  if (angle(way, p.facing) > 90.0f) return false;
  const float far = level(start, ball);
  const int32_t own_frame = nearest_frame(p.position);

  const auto comes_first = [&](const MoveNeighbour& he, const TrapView::Other& other) {
    const Vec3 his = place_after(he);
    const float aside = std::fabs(math::turn(way, direction(start, his)));
    const int32_t frame = nearest_frame(he.position);
    if (aside > 112.5f || (aside > 45.0f && frame > own_frame)) return false;
    if (frame > own_frame && std::fabs(math::turn(direction(he.position, after), he.facing)) > 100.0f) return false;
    const Vec3 off = math::turned(his - start, math::wrapped_degrees(-way));
    const bool on_the_way = far > 0.5f && off.x > -0.6f && off.x < 0.6f && off.z > 0.0f && off.z < far - 0.5f;
    if (!on_the_way && level(self.position, after) <= level(he.position, after) * 1.5f) return false;
    const float height = static_cast<float>(other.height_cm);
    return ball_at(frame).y <= height * 0.01f + (jump_height(height, other.jump, kBallRadius * 0.5f) - height / 100.0f) + 0.1f;
  };
  // Nearest first, until one is farther from the ball than he is.
  std::array<int32_t, 11> mates{};
  for (int32_t n = 0; n < 11; ++n) mates[static_cast<size_t>(n)] = n + (second_team(s.player) ? 11 : 0);
  const auto from_him = [&](int32_t n) { return level_squared(s.players[static_cast<size_t>(n)].position, p.position); };
  std::ranges::sort(mates, {}, from_him);
  std::array<int32_t, 11> opponents{};
  std::ranges::transform(s.opponents, opponents.begin(), &MoveOpponent::player);
  for (const auto& side : {mates, opponents}) {
    for (const int32_t n : side) {
      if (n < 0 || n > 21 || n == s.player) continue;
      const MoveNeighbour& he = s.players[static_cast<size_t>(n)];
      if (level_squared(he.position, ball) > square(far + 0.5f)) break;
      if (comes_first(he, view.others[static_cast<size_t>(n)])) return true;
    }
  }
  return false;
}

bool TrapRules::may_try(const TrapOrder& order, int32_t& reason) const {
  if (other_plays_ball()) return false;
  const int32_t touch = frames(20.0f, play_speed_extra() + kUsualSpeed);
  const Vec3 ball = ball_at(touch + 1);
  const auto refused = [&](TrapMiss why) {
    reason = why;
    return false;
  };
  if (level_squared(p.position, ball) > 36.0f && level_squared(p.position, ball_at(0)) > 36.0f) return refused(kNotThereYet);
  int32_t height = height_class(ball.y);
  if (height == 6) {
    const float metres = s.height / 100.0f;
    if (std::max(ball_at(frames(10.0f, play_speed_extra() + kUsualSpeed)).y, ball.y) > metres + metres) return refused(kWrongHeight);
    height = 5;
  }
  if (order.highest > 0.0f && height_class(order.highest) < height) return refused(kWrongHeight);
  if (owner_is_nearer()) return false;
  for (int32_t n = static_cast<int32_t>(static_cast<float>(touch) * 0.66f); n < touch; ++n)
    if (other_reaches_first(n)) return false;
  return true;
}

bool TrapRules::comes_from_wrong_side(BallComes comes) const {
  const float to_front = math::turn(wrapped_sum(direction({}, s.match.ball_velocity), 180.0f), p.facing);
  if (comes == BallComes::to_side_7) return !((to_front >= 0.0f && to_front < 180.0f) || to_front < -170.0f);
  if (comes == BallComes::to_side_9) return !((to_front > -180.0f && to_front <= 0.0f) || to_front > 170.0f);
  if (comes != BallComes::slow) return std::fabs(to_front) > 67.5f;
  return squared(s.match.ball_velocity) > 19.753088f && angle(p.facing, direction(p.position, ball_at(0))) > 90.0f && level_squared(ball_at(nearest_frame(p.position)), p.position) < 0.09f;
}

bool TrapRules::pressed() const {
  if (!within_lines(ball_at(static_cast<int32_t>(rate() * 0.5f)))) return true;
  return std::ranges::any_of(s.opponents, [&](const MoveOpponent& o) { return o.player >= 0 && o.player <= 21 && view.others[static_cast<size_t>(o.player)].frames_to_ball < static_cast<int32_t>(rate()); });
}

TrapRules::Search TrapRules::near_height_of_ball() const {
  float low = ball_at(0).y, high = low;
  for (int32_t n = 1; n <= static_cast<int32_t>(rate() * 20.0f / 60.0f); ++n) low = std::min(low, ball_at(n).y), high = std::max(high, ball_at(n).y);
  return {.lowest = std::min(std::max(height_class(low) - 1, 1), 5), .highest = std::min(height_class(high) + 1, 5)};
}

bool TrapRules::search_all(TrapChoice& c, TrapFit& best) const {
  const Search how = near_height_of_ball();
  if (search(c, how, best)) return true;
  if (best.verdict == TrapVerdict::later && !is_aside(c.comes)) return false;
  // 0x140799A00
  const float kmh = ball_kmh(frames(20.0f, c.play_speed + c.faster) + 1);
  if (kmh < 80.0f)
    if (TrapChoice other = c; search_further(other, how, pressed(), best)) {
      c = other;
      return true;
    }
  if (best.verdict == TrapVerdict::later) return false;
  const bool too_much = one_of(best.reason, {kTooFar, kTooFast, kAsideTooFar, kAsideTooFast});
  return (kmh > 80.0f || lost_by_others() || (too_much && kmh > 16.0f) || (c.comes != BallComes::slow && best.verdict == TrapVerdict::lost)) && search_fast(c);
}

TrapDecision choose_trap(const PlayerMovement& motion, const TrapView& view, const TrapOrder& order) {
  const TrapRules rules(motion, view);
  const MoveSituation& s = view.around;
  TrapDecision decision;
  if (!rules.may_try(order, decision.reason) || s.action == 16) return decision;
  TrapChoice c = rules.fill(order);
  if (rules.comes_from_wrong_side(c.comes)) return {.reason = kAside};
  const bool pressed = rules.pressed(), falls = s.action == 16 || s.action == 17, takes_own = one_of(s.action, {4, 5, 7}) && s.match.ball_owner == s.player;
  c.kind = 0, c.highest = falls ? view.constants.low_ball : takes_own && !pressed ? 0.4f : 3.0f;
  if (!falls && !pressed) c.height = std::min(c.height, takes_own ? 2 : 5);

  TrapFit best;
  if (rules.search_all(c, best)) decision.choice = c;
  decision.reason = best.reason;
  return decision;
}

}  // namespace pes::match
