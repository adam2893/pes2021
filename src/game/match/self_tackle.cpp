#include "match/self_tackle.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::turn;
using math::wrapped_degrees;

constexpr int32_t kWatches = 3, kLongTouch = 5, kTrap = 7, kThirdKick = 10, kTackle = 13, kSkill = 18, kDodge = 21, kDuel = 72;
constexpr int32_t kMovesOn = 2, kWaitsToKick = 17, kPresses = 52;   // BoardPlayer::work
constexpr float kReach = 5.0f, kNearMen = 10.0f, kOverhead = 3.0f;  // metres

constexpr bool presses(int32_t work) { return work >= 51 && work <= 53; }
constexpr bool passed(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }

class Decision {
 public:
  explicit Decision(const SelfTackleSituation& s) : s_(s), b_(s.board), own_(b_.players[static_cast<size_t>(s.player)]), him_(b_.players[static_cast<size_t>(s.opponent)]), aim_(s.meets.at) {}

  bool at_hand() const;                 // he is there to do it
  bool stands_right() const;            // for it to come off
  bool better_waits() const;
  bool looks_the_way() const;           // of a user's player only
  bool may_take_it() const;
  int32_t kind() const { return own_.work == kMovesOn || (own_.work == kWaitsToKick && s_.steered) ? 5 : 0; }
  const Vec3& aim() const { return aim_; }

 private:
  const Vec3& ball(int32_t frame) const { return b_.ball.point(frame).position; }
  int32_t rate() const { return static_cast<int32_t>(b_.rate); }
  float own_goal() const { return b_.kept.to_goal(s_.player, -s_.side); }
  float kmh(const Vec3& step) const { return kmh_from(math::length(step), b_.rate); }
  bool user_lets_him() const;
  bool ball_comes_to_him() const;
  bool runs_beside_him() const;
  bool may_wait_for_mates(const Vec3& own) const;
  bool kick_comes_first(const Vec3& own) const;
  bool mate_is_there() const;

  const SelfTackleSituation& s_;
  const MatchBoard& b_;
  const BoardPlayer& own_;
  const BoardPlayer& him_;
  const Vec3 aim_;
};

// With the stick alone he does it out of a run; with an order to kick that waits, only on his way to the ball.
bool Decision::user_lets_him() const {
  if (presses(own_.work)) return true;
  if (own_.work == kMovesOn) return s_.tackling.running == 2 || own_.action != kWatches || (s_.pace == 2 ? s_.tackling.at_second_pace : s_.tackling.at_most_paces);
  if (own_.work != kWaitsToKick) return false;
  const int32_t soon = static_cast<int32_t>(b_.rate * 0.1f + 0.5f);
  const float passes = direction(ball(0), plus(own_.place, static_cast<float>(soon), own_.step));
  return angle(s_.ball_way, passes) <= 20.0f || std::fabs(turn(math::direction_degrees(own_.expected), direction(own_.place, ball(soon)))) <= 15.0f;
}

// 0x140970E40, its first part
bool Decision::at_hand() const {
  const auto& nearest = nearest_to_ball(b_, side_of(s_.player));
  if (std::ranges::find(nearest, s_.player) == nearest.end() || b_.kept.squared[static_cast<size_t>(s_.player)] > kReach * kReach) return false;
  if (!s_.may_begin || own_.action == kTrap || own_.action == kDodge) return false;
  if (!is_player(s_.had.now) && s_.had.before == s_.player && s_.had.frames < rate()) return false;
  if (s_.steered && !user_lets_him()) return false;
  if (own_.work != kMovesOn && own_.work != kWaitsToKick && !presses(own_.work)) {
    const Vec3& there = ball(rate() >> 2);
    if (std::fabs(turn(math::direction_degrees(own_.expected), direction(own_.place, there))) > 22.5f || level_squared(own_.place, there) > 9.0f) return false;
  }
  return !(aim_.y > kOverhead);
}

// 0x14096F9A0: the other one runs straight away from him, or to the ball, and he runs behind at his side: he would only run into him.
bool Decision::runs_beside_him() const {
  if (angle(him_.facing, direction(him_.place, own_.place)) <= 92.0f || angle(him_.facing, math::direction_degrees(him_.expected)) >= 10.0f) return false;
  const float to_ball = b_.kept.to_ball(s_.opponent);
  if (angle(to_ball, him_.facing) >= 10.0f || angle(him_.facing, own_.facing) >= 90.0f || angle(own_.facing, math::direction_degrees(own_.expected)) >= 10.0f) return false;
  Vec3 ahead = him_.place;
  go(ahead, to_ball, 2.5f);
  const float behind = math::ramp_up(angle(him_.facing, direction(him_.place, own_.place)), 110.0f, 150.0f);
  return behind > 0.0f && level(ahead, own_.place) <= (behind * 0.4f + 0.65f) + 2.5f;
}

// He need not risk it: mates stand behind him, or he is among the last ones or deep in his own half, while the opponent's touch is still far off.
bool Decision::may_wait_for_mates(const Vec3& own) const {
  const float home = s_.side > 0.0f ? 270.0f : 90.0f, to_goal = own_goal();
  const float way = wrapped_degrees(turned_towards(home, to_goal, std::fabs(turn(home, to_goal)) * 0.75f));
  const auto covers = [&](int32_t mate) {
    const Vec3& there = b_.players[static_cast<size_t>(mate)].place;
    const float far = level_squared(there, own);
    return std::ranges::find(s_.goalkeepers, mate) == s_.goalkeepers.end() && far < kNearMen * kNearMen && far > 1.0f && angle(way, direction(own, there)) < 30.0f;
  };
  const int32_t first = 11 * side_of(s_.player);
  for (int32_t mate = first; mate < first + 11; ++mate)
    if (covers(mate)) return false;
  if (s_.since_touch <= rate() / 9) return false;
  // How far his touch is off, falling along a sine: 1 at the start of the movement. Whoever stands has none.
  const float until = him_.touch != 0 && him_.gait != kGaitStands && him_.played <= him_.touch
                          ? math::table_sine(math::ramp_down(static_cast<float>(him_.played), 0.0f, static_cast<float>(him_.touch)) * 90.0f, 1.0f) : 1.0f;
  if (s_.side * own.x <= -28.0f && s_.tackling.deep > until) return true;
  return std::fabs(b_.last_line[static_cast<size_t>(side_of(s_.player))] - own_.place.x) < kNearMen && s_.tackling.near_own_line > until;
}

// The opponent kicks before he can be there.
bool Decision::kick_comes_first(const Vec3& own) const {
  if (!kicks_in_play(him_.action) || him_.touch == 0) return false;
  const float far = level(own, aim_);
  const int32_t left = him_.touch - him_.played, needs = s_.soonest[far > 1.5f ? 2 : far > 1.0f ? 1 : 0];
  const float spared = s_.aggressive == 1 ? 0.1f : s_.aggressive == 2 ? 0.125f : 0.075f;
  return left > 0 && left < (needs == 0 ? 17 : needs) - static_cast<int32_t>(static_cast<float>(rate()) * spared);
}

// A team mate tackles already or is about to take the ball.
bool Decision::mate_is_there() const {
  const int32_t first = 11 * side_of(s_.player);
  for (int32_t number = first; number < first + 11; ++number) {
    const BoardPlayer& mate = b_.players[static_cast<size_t>(number)];
    if (level_squared(mate.place, own_.place) > kNearMen * kNearMen || mate.touch == 0) continue;
    // The original compares the mate's touch with the frame that the opponent's movement is in.
    if (mate.action == kTackle && mate.touch >= him_.played && mate.touch >> 1 <= him_.played) return true;
    if (mate.action == kTrap && mate.touch >= mate.played && level(own_.place, ball(1)) > level(mate.place, ball(1)) * 1.5f) return true;
  }
  return false;
}

// He is nearer to the ball than the opponent, and it moves on or lies there for him.
bool Decision::ball_comes_to_him() const {
  const float to_ball = direction(own_.place, ball(1));
  return angle(to_ball, own_.facing) < 90.0f && (angle(s_.ball_way, own_.facing) < 90.0f || kmh_from(level(ball(2), ball(1)), b_.rate) < 5.0f);
}

// 0x14096FDA0
bool Decision::stands_right() const {
  if (s_.keeper_holds || s_.touch_kind == 8) return false;
  const float soon = b_.rate * 0.05f;
  const Vec3 own = own_.place + soon * s_.goes, his = him_.place + soon * s_.opponent_goes;
  if (passed(s_.touch_kind) && (is_player(s_.touched_by) ? side_of(s_.touched_by) : 0) == side_of(s_.player)) return false;   // nobody counts for the first team
  if (angle(own_.facing, b_.kept.to_ball(s_.player)) > 135.0f) return false;
  const float from_him = level(his, ball(1)), from_own = level(own, ball(1)), to_ball = direction(own, ball(1));
  if (angle(own_.facing, direction(own, his)) > 112.5f || from_him > 2.0f) return false;
  if (std::fabs(math::turned(own - his, against(direction(his, ball(1)))).x) < 0.8f && from_him > from_own && angle(to_ball, own_.facing) < 90.0f &&
      (angle(s_.ball_way, own_.facing) < 90.0f || kmh_from(level(ball(2), ball(1)), b_.rate) < 5.0f))
    return false;
  if (!is_player(b_.owner) && std::fabs(math::turned(aim_ - his, against(direction(aim_, ball(1)))).x) < 1.0f && level_squared(aim_, ball(1)) > level_squared(aim_, his)) return false;
  const float to_aim = direction(own, aim_);
  if (own_.action != kDuel) {
    if (s_.aggressive == 0 && runs_beside_him()) return false;
    const float from = direction(him_.place, own_.place);
    if (on_his_feet(him_.action) && angle(him_.facing, from) > 135.0f) {   // he comes from behind
      const float narrow = s_.aggressive == 1 ? 11.25f : s_.aggressive == 2 ? 0.0f : 45.0f;
      if (narrow > std::fabs(turn(to_aim, wrapped_degrees(from))) && std::fabs(turn(own_.facing, to_aim)) <= 25.0f) return false;
    }
  }
  if (own_.work != kPresses && own_.work != kPresses + 1 && may_wait_for_mates(own)) return false;
  return !kick_comes_first(own) && !mate_is_there();
}

// 0x1409F9600
bool Decision::may_take_it() const {
  if (!is_player(s_.opponent) || side_of(s_.opponent) == side_of(s_.player)) return false;
  const Vec3& now = ball(0);
  // The opponent is between him and the ball... or he is, right behind the ball.
  const bool cut_off = std::fabs(math::turned(own_.place - him_.place, against(direction(him_.place, now))).x) < 0.3f && level_squared(him_.place, now) > level_squared(own_.place, now);
  const float usual = static_cast<float>(s_.soonest_trap);
  const int32_t early = static_cast<int32_t>(usual * (him_.action == kThirdKick && s_.opponent_ball_use == 4 ? 0.3f : 0.4f));
  if (him_.touch != 0 && him_.touch + 1 > him_.played && him_.played > early && !cut_off &&
      (math::length(step_if_moves(him_.step, him_.gait, b_.rate)) != 0.0f || him_.has_way || him_.gait != kGaitStands))
    return false;
  if (him_.action == kSkill && ((him_.row - 73) & 0xFFFA) == 0) return false;
  const int32_t time = s_.soonest_trap == 0 ? 17 : s_.soonest_trap;
  const Vec3& there = ball(time);
  const float to_there = direction(own_.place, there);
  if (!runs_with_ball(him_.action) && him_.action != kSkill && him_.action != kTrap && !kicks_in_play(him_.action) && him_.action != kDuel) return true;
  if (s_.tackling.running == 1 && level(b_.ball.velocity, {}) < 0.00000011920929f) return true;

  const int32_t quarter = 25 * time / 100;
  const auto from_ball = [&](const BoardPlayer& p) { return level(plus(p.place, static_cast<float>(quarter), p.step), ball(quarter)); };
  bool shields = !cut_off;
  if (shields && angle(own_.facing, him_.facing) < 60.0f && std::fabs(turn(direction(him_.place, ball(1)), direction(him_.place, own_.place))) <= 85.0f && from_ball(him_) >= from_ball(own_)) shields = false;
  const TrapConstants::Contested& c = s_.trapping.contested;
  if (shields) {
    const Vec3 his = him_.gait == kGaitSlows ? him_.place : plus(him_.place, static_cast<float>(75 * time / 100), him_.expected);
    if (c.applies != 0) {
      if (std::fabs(ball(1).y - ball(0).y) < per_frame(c.kmh_up, b_.rate) && there.y < c.height && square(c.metres) < level_squared(own_.place, there) && level_squared(his, there) < 2.25f) return false;
    } else if (level(his, there) < 1.5f) {
      return false;
    }
  }
  const float to_him = direction(own_.place, him_.place);
  if (angle(own_.facing, to_him) < 80.0f) {
    if (c.applies != 0) {
      if (angle(direction(there, him_.place), direction(there, own_.place)) < 45.0f && level_squared(own_.place, there) > level_squared(him_.place, there)) return false;
    } else {
      const float goes = math::direction_degrees(own_.expected);
      if (std::fabs(turn(wrapped_degrees(goes), to_there)) >= 33.75f || angle(goes, own_.facing) >= 45.0f) return false;
    }
  }
  if (c.applies != 0) return true;
  if (gait_stands(own_.gait)) return false;
  return std::fabs(turn(own_.facing, to_there)) >= 20.0f || angle(own_.facing, to_him) >= 20.0f || std::fabs(turn(own_.facing, him_.facing)) <= 145.0f;
}

// 0x140971450
bool Decision::better_waits() const {
  const float faced = std::fabs(turn(own_.facing, him_.facing)), to_aim = direction(own_.place, aim_);
  if (is_player(b_.owner) && !may_take_it()) return false;
  if (std::fabs(turn(own_.facing, to_aim)) < 20.0f && faced > 160.0f && angle(own_.facing, direction(own_.place, him_.place)) < 20.0f && level(own_.place, him_.place) < 4.0f) return false;
  if (runs_with_ball(him_.action)) {
    if (him_.touch != 0 && him_.played < him_.touch + 4 && him_.has_way) return false;
  } else {
    if (him_.action == kTrap) return false;
    if (him_.action == 16 || him_.action == 17 || !is_player(b_.owner)) return true;
  }
  const float his = level_squared(him_.place, aim_);
  if (kmh(him_.expected) >= 3.0f || him_.has_way) {
    if (angle(own_.facing, to_aim) < 50.0f && his - level_squared(own_.place, aim_) > square(math::ramp_up(faced, 110.0f, 160.0f) + 1.75f) &&
        s_.since_touch > static_cast<int32_t>(b_.rate * (is_player(b_.owner) && b_.owner != s_.player ? s_.trapping.waiting.owned : 0.0f)))
      return true;
  } else if (his > 1.0f) {
    return true;
  }
  return somebody_between(b_, s_.player, 1.0f);
}

bool Decision::looks_the_way() const {
  if (!s_.steered) return true;
  if (own_.work == kPresses) return !is_player(b_.owner) || !in_lane(own_.place, him_.place, him_.facing, 1.2f, 0.0f, 2.0f);   // not from right behind
  const float limit = kmh_from(level(own_.expected, {}), b_.rate) >= 8.0f ? 65.0f : 90.0f;
  return angle(own_.facing, direction(own_.place, aim_)) <= limit;
}

}  // namespace

bool takes_without_tackle(const SelfTackleSituation& s) { return is_player(s.opponent) && Decision(s).may_take_it(); }

std::optional<SelfTackle> tackles_by_himself(const SelfTackleSituation& s, const std::function<bool(int32_t kind, const Vec3& aim)>& reaches) {
  if (!is_player(s.opponent)) return {};
  const Decision d(s);
  if (!d.at_hand() || !d.stands_right() || !reaches(d.kind(), d.aim()) || !d.looks_the_way() || d.better_waits()) return {};
  return SelfTackle{s.meets.elsewhere ? 5 : 0, d.aim()};
}

}  // namespace pes::match
