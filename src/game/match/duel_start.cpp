#include "match/duel_start.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "match/pitch_math.h"

namespace pes::match {
namespace {

constexpr bool runs_with_ball(int32_t action) { return action >= 4 && action <= 6; }   // 0x140A6E150
constexpr bool traps(int32_t action) { return action == 7; }                           // 0x140A6E5E0
constexpr bool kicks(int32_t action) { return action >= 8 && action <= 10; }           // 0x140A6E340
constexpr bool tackles(int32_t action) { return action == 13; }                        // 0x140A6E580
constexpr bool is_bound(int32_t action) { return action == 73 || action == 75 || action == 76 || (action >= 79 && action <= 89); }  // 0x140A6E110; what they are is not established

constexpr int32_t kPresses = 5, kChasesOwnBall = 37, kGoesForIt = 43, kPressing = 52;   // work: what his decision has him do; 52 is the press button (press.h), 37 and 43 are guesses

bool shields_or_waits(const DuelBody& b) { return b.action == kDuel && ((b.duel_step >= 4 && b.duel_step <= 6) || (b.duel_step >= 11 && b.duel_step <= 15)); }
bool meets(const DuelBody& b) { return b.action == kDuel && (b.duel_step == 6 || b.duel_step == 13); }

// In the frame of somebody who faces that way: x to his side, z ahead.
Vec3 seen(const Vec3& v, float facing) { return math::turned(v, math::wrapped_degrees(facing * -1.0f)); }
// The first of the two places on the way from a to b that lie `radius` from the centre, as a share of it. The way's length counts over the ground, the rest in space.
bool enters(const Vec3& a, const Vec3& b, const Vec3& centre, float radius, float& share) {  // 0x140A907C0
  const float far = square(b.z - a.z) + square(b.x - a.x);
  if (far == 0.0f) return false;
  const Vec3 off = a - centre;
  const float along = ((b.y - a.y) * off.y + (b.x - a.x) * off.x) + (b.z - a.z) * off.z;
  const float inside = along * along - (((off.y * off.y + off.x * off.x) + off.z * off.z) - radius * radius) * far;
  if (std::fabs(inside) < 0.00000011920929f || inside <= 0.0f) return false;    // touching it does not count here
  const float root = std::sqrt(inside), first = (-along - root) / far, second = (root - along) / far;
  share = std::min(first < 0.0f ? 100.0f : first, second < 0.0f ? 100.0f : second);
  return share < 1.0f;
}

class Start {
 public:
  explicit Start(const DuelSituation& situation) : s(situation), own(situation.own), other(situation.other) {}
  DuelStep first(int32_t& way) const;
  bool may_begin(bool lets_go) const;

 private:
  const DuelSituation& s;
  const DuelBody &own, &other;

  const Vec3& ball(int32_t frames) const { return s.ball.point(frames).position; }
  // Now (frame 0) in space, height included; later over the ground only. 0x140A57650
  float ball_kmh(int32_t frame) const {
    return kmh_from(frame ? level({}, s.ball.step(frame + 1, s.rate)) : math::length(s.ball.step(0, s.rate)), s.rate);
  }
  float ball_heads() const { return math::direction_degrees(s.ball.step(1, s.rate)); }
  int32_t second() const { return static_cast<int32_t>(s.rate); }
  bool is_ahead() const;
  float ahead_kmh(const DuelBody& b) const { return kmh_from(seen(b.step, b.facing).z, s.rate); }
  static float pushed_off(const DuelBody& b) { return math::turn(b.facing, b.pushed_way); }
  float to_target() const { return level_squared(own.place, s.wanted); }
  float side_of_target() const;                      // least angle between the way to his target and the ways to the other's body
  bool still_on_the_way() const;                     // 0x140781650
  bool about_to_touch(const DuelBody& b) const {
    const int32_t left = b.touch - b.frame;
    return b.touch != 0 && left > 0 && static_cast<float>(left) < s.rate * 5.0f / 60.0f + 0.5f;
  }
  bool shields() const;                              // 0x1407792D0
  bool side_by_side() const;                         // 0x14077B7D0
  bool wait_for_high_ball() const;                   // 0x14077BD00
  bool can_shield(int32_t& way) const;               // 0x14077A240
  bool can_get_between() const;                      // 0x140779770
  bool can_lean() const;                             // 0x14077BEF0
};

bool Start::is_ahead() const {                       // 0x1407791A0
  if (shields_or_waits(other) && !(own.in_contact && angle(own.facing, own.pushed_way) < 60.0f)) return false;
  return seen(other.place - own.place, own.facing).z < 0.0f;
}

float Start::side_of_target() const {
  const float way = direction(own.place, s.wanted);
  float least = 360.0f;
  for (const Vec3* part : {&other.place, &other.right_foot, &other.left_foot, &other.hand, &other.hand}) least = std::min(least, std::fabs(math::turn(way, direction(own.place, *part))));
  return least;
}

bool Start::still_on_the_way() const {
  const float far = level_squared(own.step + own.place, s.wanted);
  return far > 1.0f || (own.work == kPressing && far > 0.25f);
}

bool Start::shields() const {
  if (s.pressed) return true;
  const auto plays = [](const DuelBody& b) { return runs_with_ball(b.action) || traps(b.action); };
  bool mine = plays(own);
  if (own.action == kDuel && own.duel_step >= 11 && own.duel_step <= 15) mine = true;
  if (other.action == kDuel && other.duel_step >= 11 && other.duel_step <= 15) mine = false;
  const Vec3& end = ball(249);                       // over the goal line beside the goal: a corner or a goal kick
  if (std::fabs(end.x) >= s.half_length && std::fabs(end.z) >= s.half_goal && s.half_width >= std::fabs(end.z) && own.nearest && other.nearest)
    return (s.last_touch > 10 && s.last_touch < 22) != (own.player > 10 && own.player < 22);
  return mine;
}

bool Start::side_by_side() const {
  if (!own.in_contact || !other.in_contact) return false;
  if (std::fabs(math::turn(own.facing, other.facing)) > (meets(other) ? 100.0f : 80.0f)) return false;
  const bool ahead = is_ahead();
  const DuelBody &front = ahead ? own : other, &rear = ahead ? other : own;
  if (front.gait != 1 && front.gait != 5) {
    const float speed = ahead_kmh(front);
    if (speed > 0.0f && (speed >= 8.0f || front.gait == 2) && !shields_or_waits(other) && (!runs_with_ball(front.action) || speed >= 18.0f)) return false;
  }
  if (!ahead && !traps(own.action) && seen(s.wanted - other.place, other.facing).z < 0.0f) return false;
  if (!meets(front) && (std::fabs(pushed_off(front)) > 80.0f || std::fabs(pushed_off(rear)) < 100.0f)) return false;
  if (s.owner == own.player || runs_with_ball(own.action) || is_bound(own.action) || own.work == kChasesOwnBall || (!traps(own.action) && side_of_target() > 60.0f && to_target() > 1.0f) || other.falls) return false;

  if (front.work == kPresses || front.first_at_ball) {      // the ball comes from ahead of him
    const Vec3 step = s.ball.step(1, s.rate);
    if (square(step.z) + square(step.x) > square(per_frame(30.0f, s.rate)) && angle(ball_heads(), front.facing) > 150.0f && angle(ball_heads(), front.ball_way) < 15.0f) {
      if (ball(1).y < 1.5f && ball(second() / 5).y < 1.5f) return true;
      if (to_target() < 16.0f) return true;
    }
  }
  if (!ahead && (traps(front.action) || kicks(front.action) || runs_with_ball(front.action)) && front.ball_use > 1 && (front.clip != 1219 || front.frame <= front.touch)) return true;
  if (shields_or_waits(other) && !ahead) return true;
  return ahead && own.work == kGoesForIt;
}

bool Start::wait_for_high_ball() const {
  if (!own.in_contact || !other.in_contact || std::fabs(math::turn(own.facing, other.facing)) > 80.0f || own.work != kPresses || other.work != kPresses) return false;
  if (ahead_kmh(own) > 8.0f || ahead_kmh(other) > 8.0f || ball(0).y < 2.0f || ball(frames_of(36.0f, s.rate)).y < 2.0f) return false;
  const bool ahead = is_ahead();
  const DuelBody &front = ahead ? own : other, &rear = ahead ? other : own;
  return std::fabs(pushed_off(front)) <= 70.0f && std::fabs(pushed_off(rear)) >= 110.0f && to_target() <= 16.0f && (side_of_target() <= 60.0f || !still_on_the_way());
}

bool Start::can_shield(int32_t& chosen) const {
  if (!shields() || ahead_kmh(own) > 22.0f || s.hurries) return false;
  int32_t frames = 2 * second() / 5;
  if (about_to_touch(other) || !(s.rate * 0.5f > static_cast<float>(own.closed_frames))) return false;

  int32_t way = 4;
  const bool plays = runs_with_ball(own.action) || traps(own.action);
  if (s.pressed && s.constants.by_itself[3] && ahead_kmh(other) < 19.0f) way = 3;
  if (way == 4 && to_target() < 4.0f) {
    if (s.constants.by_itself[0] && !s.pressed) way = 0;
  } else if (way == 4 && plays && ball_kmh(1) > 5.0f && s.constants.by_itself[1] && angle(direction(own.place, s.wanted), ball_heads()) < 20.0f) {
    way = 1;                                         // he follows the ball that he has played on
  } else if (way == 4 && plays && s.constants.by_itself[2]) {
    const float to = direction(own.place, s.wanted), off_target = std::fabs(math::turn(own.facing, to));
    const float off_ball = std::fabs(math::turn(to, direction(ball(1), other.step + other.place)));
    int32_t comes_down = 0;                          // the first frame in which the ball is lower than a metre
    while (comes_down < 249 && !(1.0f > ball(comes_down).y)) ++comes_down;
    const bool high = level_squared(ball(second() / 3), own.place) < 9.0f && comes_down > second() / 3;
    if (off_target > (high ? 0.0f : 80.0f) && off_ball > 100.0f) way = 2;
  }

  // No second opponent may be about to reach the ball from the front.
  for (const DuelBody& o : s.others.first(std::min<size_t>(s.others.size(), 10))) {
    if (o.player == other.player || std::fabs(math::turn(ball_heads(), math::wrapped_degrees(o.ball_way))) > 90.0f) continue;
    const float half = static_cast<float>(second() >> 1);
    const float now = level_squared(ball(1), o.step + o.place), later = level_squared(ball(second() >> 1), plus(o.place, half, o.step));
    if (now < 4.0f || later < 4.0f) return false;
    if (now > 100.0f && later > 100.0f) break;
  }

  float turn = 0;
  const bool blocked = in_the_way_of_shielding(s, turn);
  if (way > (blocked ? 3 : 1)) return false;
  if (!blocked) frames /= 2;
  bool there = false;
  Vec3 place = place_shielding(s, frames, there);
  if (!blocked) {                                    // time to walk there
    const int32_t walk = std::min(static_cast<int32_t>(level(own.place, place) / per_frame(15.0f, s.rate) + 0.5f), second());
    if (walk > frames) frames = walk, place = place_shielding(s, frames, there);
  }
  if (!there) return false;
  const float off = std::fabs(math::turn(own.facing, direction(place, ball(frames + 1))));
  if (way == 3 ? off > 110.0f || off < 80.0f : off > (way == 0 ? 100.0f : 90.0f)) return false;
  if (way == 2 && own.touch != 0 && (own.touch >> 1) < own.frame && own.frame <= own.touch) return false;
  if (std::fabs(math::turn(own.facing, other.facing)) > 135.0f) return false;

  const float far = level_squared(place, own.place);
  if (way == 2) {
    const float apart = angle(own.way, other.way), share = apart > 45.0f ? (apart < 90.0f ? (apart - 45.0f) / 45.0f : 1.0f) : 0.0f;
    if (far > square(share * 0.6f + 1.2f)) return false;
  } else if (far > 4.0f) {
    return false;
  }
  if (way != 3) {
    const Vec3 step = s.ball.step(frames + 1, s.rate);
    if (square(step.z) + square(step.x) > square(per_frame(12.0f, s.rate))) return false;
  }
  if (seen(place - own.place, own.facing).z < -1.0f) return false;
  if (!blocked && seen(other.place - own.place, direction(own.place, ball(1))).z > 0.0f) return false;
  chosen = way;
  return true;
}

bool Start::can_get_between() const {
  if (!s.constants.by_itself[4]) return false;
  if (s.ball.drops.frames[0] != 0 && level_squared(ball(0), s.ball.drops.position[0]) > level_squared(ball(0), own.place)) return false;
  if (s.pressed || own.work != kPresses || (other.work == kPresses && own.ball_distance > other.ball_distance) || ahead_kmh(own) > 22.0f || s.hurries) return false;
  if (seen(other.place - own.place, direction(own.place, ball(0))).z > 0.0f || angle(ball_heads(), own.ball_way) > 45.0f) return false;
  if (const float speed = ball_kmh(0); speed < 10.0f || speed > 45.0f || about_to_touch(other)) return false;

  int32_t frames = 2 * second() / 5;
  float turn = 0;
  const bool blocked = in_the_way(s, turn);
  if (blocked && kicks(own.asked)) return false;
  if (!blocked) frames /= 2;
  bool there = false;
  Vec3 place = place_between(s, frames, there);
  if (!blocked) {
    const int32_t walk = std::min(static_cast<int32_t>(level(own.place, place) / per_frame(15.0f, s.rate) + 0.5f), second());
    if (walk > frames) place = place_between(s, walk, there);
  }
  if (!there || std::fabs(math::turn(own.facing, direction(place, ball(second() / 5 + 1)))) > 90.0f || std::fabs(math::turn(own.facing, other.facing)) > 135.0f) return false;
  const float far = level_squared(place, own.place), his = level_squared(place, other.place);
  if (far > 2.25f || (far > 1.0f && his / far < 0.25f)) return false;
  if (blocked && seen(place - own.place, own.facing).z < -1.0f) return false;
  return (far * 0.9f) * 0.9f <= square(std::sqrt(his));
}

bool Start::can_lean() const {
  if (tackles(own.action)) {
    if ((own.kind >= 1 && own.kind <= 4) || own.kind == 8) return false;
  } else if (kicks(own.action)) {
    if (own.ball_use <= 1) return false;
  } else if (!traps(own.action)) {
    return false;
  }
  const Vec3 to = seen((other.step + other.place) - (own.step + own.place), own.body_facing);
  const float side = std::fabs(to.x);
  if (to.z < 0.0f || (side > 0.3f && std::fabs(math::turn(0.0f, math::direction_degrees(to))) > 45.0f) || (to.z > 0.8f && !own.in_contact)) return false;
  if (kmh_from(seen(other.step, own.body_facing).z, s.rate) > 8.0f || !(s.rate * 0.5f > static_cast<float>(other.closed_frames)) || (tackles(own.action) && own.before == kDuel)) return false;
  if (!(other.action == kDuel && (other.duel_step == 6 || (other.duel_step >= 11 && other.duel_step <= 15)))) {
    if ((!traps(other.action) && !kicks(other.action)) || angle(own.body_facing, other.body_facing) >= 90.0f || angle(own.facing, direction(own.place, other.place)) >= 70.0f || side >= 0.75f) return false;
  }
  return level_squared(own.place, other.place) < 9.0f && angle(own.facing, other.facing) < 90.0f;
}

bool Start::may_begin(bool lets_go) const {
  if (own.action == 0 || own.action == 2 || own.action == 3) return true;
  const bool plays = runs_with_ball(own.action) || traps(own.action);
  // The ball has stopped at his feet and he waits with it.
  if (plays && level_squared(s.ball.step(0, s.rate), {}) < square(per_frame(3.0f, s.rate)) && own.ball_distance < 1.0f && (own.clip == 3509 || own.clip == 3513)) return true;
  const bool comes = traps(own.action) && angle(ball_heads(), own.ball_way + 180.0f) > 90.0f, touch_first = own.before == kDuel || comes;
  if (plays && lets_go && !(touch_first && own.touch != 0 && own.frame <= own.touch)) return true;
  if (tackles(own.action) || kicks(own.action) || traps(own.action)) {   // he leans on the opponent out of these
    if (!lets_go || other.player > 21) return false;
    if (can_lean()) return true;
  }
  return own.clip == 2957 || own.clip == 2958;
}

DuelStep Start::first(int32_t& way) const {
  way = 4;
  if (other.player > 21 || !own.chest_up || !other.chest_up) return DuelStep::none;
  const DuelStep on_owner = s.owner == other.player ? DuelStep::leans_on_owner : DuelStep::leans;
  if (side_by_side()) return is_ahead() ? (s.owner == own.player ? DuelStep::shields_still : DuelStep::ahead) : on_owner;
  if (wait_for_high_ball()) return is_ahead() ? DuelStep::ahead : DuelStep::leans;
  if (can_shield(way)) return DuelStep::shields;
  if (can_get_between()) return DuelStep::gets_between;
  return can_lean() ? on_owner : DuelStep::none;
}

// The place lies ahead of him, the ball is off his way there, and so is the opponent.
bool blocks(const DuelSituation& s, const Vec3& place, const Vec3& from, const Vec3& to, float behind, float& turn) {
  if (seen(place - s.own.place, s.own.facing).z < behind) return false;
  const float off = math::turn(s.own.facing, direction(place, to));
  if (std::fabs(off) <= 15.0f || angle(direction(from, s.own.place), direction(from, s.other.place)) <= 15.0f) return false;
  turn = off;
  return true;
}

}  // namespace

DuelConstants decode_duel_constants(std::span<const uint8_t> section) {
  DuelConstants c;
  if (section.size() < 36) return c;
  for (size_t i = 0; i < c.by_itself.size(); ++i) c.by_itself[i] = section[13 + i] != 0;
  c.by_button = section[18] != 0;
  std::memcpy(&c.touches, section.data() + 20, sizeof c.touches);
  return c;
}

Vec3 place_between(const DuelSituation& s, int32_t frames, bool& there) {
  there = false;
  if (s.other.player > 21) return {s.own.place.x, 0.0f, s.own.place.z};
  const Vec3 next = s.other.step + s.other.place, later = plus(s.other.place, static_cast<float>(frames + 1), s.other.step), ball = s.ball.point(1).position;
  const float heads = direction(ball, s.ball.point(static_cast<int32_t>(s.rate)).position), far = level(ball, s.own.place);
  Vec3 ahead = ball;                                 // as far on as the player has to go
  go(ahead, heads, far);
  Vec3 result;
  bool close = level_squared(ahead, next) < 0.49f;
  if (!close) {
    const Vec3 off = seen(next - Vec3{(ball.x + ahead.x) * 0.5f, (ahead.y + ball.y) * 0.5f, (ball.z + ahead.z) * 0.5f}, heads);
    close = off.x > -0.7f && 0.7f > off.x && off.z > -(far * 0.5f) && far * 0.5f > off.z;
  }
  if (close) {
    result = plus(next, 0.3f, math::unit(ball - next)), there = true;
  } else {
    result = plus(ahead, 0.7f, math::unit(later - ahead));
    const float side = math::turn(heads, direction(ball, next)) < 0.0f ? -90.0f : 90.0f;
    Vec3 from = ball, to = ahead;                    // the ball's way, moved to the opponent's side
    go(from, math::wrapped_degrees(heads + side), 0.7f), go(to, math::wrapped_degrees(heads + side), 0.7f);
    const auto share = meeting(next, later, from, to), of_ball = meeting(from, to, next, later);
    if (share && of_ball && *share > 0.0f && *share < 1.0f && *of_ball > 0.0f && *of_ball < 1.0f) {
      result = plus(next, *share, later - next), there = true;
    } else if (float at = 0; enters(next, later, ahead, 0.7f, at)) {
      result = plus(next, at, later - next), there = true;
    }
  }
  result.y = 0.0f;
  return result;
}

Vec3 place_shielding(const DuelSituation& s, int32_t frames, bool& there) {
  there = false;
  if (s.other.player > 21) return {s.own.place.x, 0.0f, s.own.place.z};
  Vec3 ball = s.ball.point(frames + 1).position;
  ball.y = 0.0f;
  const Vec3 next = s.other.step + s.other.place, later = plus(s.other.place, static_cast<float>(frames + 1), s.other.step);
  if (level_squared(ball, next) < 1.0f) {
    Vec3 close = plus(next, 0.05f, math::unit(ball - next));
    close.y = 0.0f;
    return close;
  }
  Vec3 result = plus(ball, 1.0f, math::unit(next - ball));
  if (level_squared(result, s.own.place) < 0.01f) result = s.own.place;
  float at = 0;
  there = enters(next, later, ball, 1.0f, at);
  result.y = 0.0f;
  return result;
}

bool in_the_way(const DuelSituation& s, float& turn) {
  if (s.own.player > 21 || s.other.player > 21) return false;
  bool there = false;
  const Vec3 place = place_between(s, 2 * static_cast<int32_t>(s.rate) / 5, there), ball = s.ball.point(1).position;
  Vec3 ahead = ball;
  go(ahead, direction(ball, s.ball.point(static_cast<int32_t>(s.rate)).position), level(ball, s.own.place) - 1.0f);
  return blocks(s, place, ahead, ahead, 0.0f, turn);
}

bool in_the_way_of_shielding(const DuelSituation& s, float& turn) {
  if (s.own.player > 21 || s.other.player > 21) return false;
  bool there = false;
  const int32_t frames = 2 * static_cast<int32_t>(s.rate) / 5;
  const Vec3 place = place_shielding(s, frames, there), &ball = s.ball.point(frames + 1).position;
  return blocks(s, place, ball, ball, -0.2f, turn);
}

bool may_begin_duel(const DuelSituation& s, bool lets_go) { return Start(s).may_begin(lets_go); }
DuelStep first_duel_step(const DuelSituation& situation, int32_t& way) { return Start(situation).first(way); }

}  // namespace pes::match
