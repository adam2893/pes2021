#include "match/take_ball.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/dodge_aside.h"
#include "match/match_state.h"
#include "match/pitch_lines.h"
#include "match/self_tackle.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kTraps = 7, kTackles = 13, kStaggers = 16, kSkill = 18, kDodges = 21;    // actions
constexpr int32_t kLofted = 3, kShot = 5, kLetGo = 8, kDeflection = 13;                    // kinds of touch

constexpr bool passed(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
constexpr int32_t counted_side(int32_t player) { return is_player(player) ? side_of(player) : 0; }   // nobody counts for the first team

class Taking {
 public:
  explicit Taking(const TakingSituation& s) : s_(s), b_(s.board), own_(b_.players[static_cast<size_t>(s.player)]), side_(side_of(s.player)), last_(s.history.touches[0]) {}

  bool is_his_turn() const;
  bool waits() const { return b_.frame - last_.frame < static_cast<int32_t>(b_.rate * wait()); }
  bool is_on_goal() const;
  bool others_take_it() const;

 private:
  float wait() const;
  float kmh_of_ball() const { return 3.6f * level(b_.ball.velocity, {}); }

  const TakingSituation& s_;
  const MatchBoard& b_;
  const BoardPlayer& own_;
  int32_t side_;
  const BallHistory::Touch& last_;
};

// 0x1409FA400, 0x1409FA520
bool Taking::is_his_turn() const {
  const auto me = static_cast<size_t>(s_.player);
  if (b_.kept.squared[me] > 100.0f || own_.action == kSkill || (kicks_in_play(own_.action) && own_.played <= own_.touch)) return false;
  if (b_.owner == s_.player ? own_.action != kStaggers && own_.action != kDodges : is_player(b_.owner) && side_of(b_.owner) == side_) return false;
  if (s_.keeper_holds || penalty_taker_at_ball(s_.history) == s_.player) return false;
  if (last_.player == s_.player && last_.restart != 0 && last_.restart != kLetGo) return false;
  const auto& arrivals = b_.arrivals[static_cast<size_t>(side_)];
  const auto order = std::ranges::find(arrivals, s_.player, &Arrival::player) - arrivals.begin();
  const auto first = b_.kept.squared.begin() + 11 * side_;
  return order < 4 || std::ranges::count_if(first, first + 11, [&](float squared) { return squared < b_.kept.squared[me]; }) <= 1;
}

// Seconds after the last touch in which he leaves it alone.
float Taking::wait() const {
  const TrapConstants::Waiting& c = s_.trapping.waiting;
  if (is_player(b_.owner)) return b_.owner == s_.player ? c.after_mate : c.owned;
  const bool pass = passed(last_.kind);
  const float quick = math::ramp_up(static_cast<float>(s_.ball_winning), 40.0f, 99.0f), later = 0.1f - quick * quick * 0.1f;
  float wait = pass && counted_side(last_.player) == side_ ? c.after_mate : later + c.after_others;
  if (last_.kind == kShot || (last_.kind == kLofted && b_.ball.peak_height > 0.75f)) wait = later + (kmh_of_ball() <= 80.0f ? c.after_shot : c.after_fast_shot);
  if (pass && last_.player == s_.player) return wait * 3.0f;
  const BallHistory::Run& before = s_.history.runs[1];
  return before.owner == s_.player && b_.frame - before.last < static_cast<int32_t>(b_.rate * (wait + wait)) ? wait + wait : wait;
}

// A mate's shot on its way into the goal, also after it has come off somebody.
bool Taking::is_on_goal() const {
  const BallHistory::Touch& shot = last_.kind == kDeflection ? s_.history.touches[1] : last_;
  if (shot.kind != kShot || counted_side(shot.player) != side_) return false;
  const Vec3 ball = b_.ball.point(0).position;
  const float x = s_.side * b_.pitch.goal.line, one = direction(ball, {x, 0, b_.pitch.goal.half_width}), other = direction(ball, {x, 0, -b_.pitch.goal.half_width});
  const float between = math::turn(one, other), middle = math::wrapped_degrees(one + between * 0.5f);
  return angle(s_.ball_way, middle) < std::fabs(between) + 30.0f && kmh_of_ball() >= 35.0f;
}

// Somebody else is about to play it.
// shortcut: mates whose decision sends them to the ball count only once they do something with it; add the decisions with slice D (0x1409FAD28)
bool Taking::others_take_it() const {
  const Vec3& next = b_.ball.point(1).position;
  for (int32_t number = 0; number < 22; ++number) {
    if (number == s_.player) continue;
    const BoardPlayer& he = b_.players[static_cast<size_t>(number)];
    const bool mate = side_of(number) == side_;
    const int32_t rest = he.touch - he.played;
    if ((he.action == kTraps || he.action == kSkill) && rest >= 0) {
      if (mate || level(own_.place, next) > level(he.place, next)) return true;
      if (angle(own_.facing, he.facing) > 45.0f || rest < static_cast<int32_t>(b_.rate * 0.2f + 0.5f)) return true;
    }
    if (!mate) continue;
    if (((kicks_in_play(he.action) && !he.gave_up) || he.action == kTackles) && rest > 0 && rest < s_.soonest - 2) return true;
    if (saves_or_picks_up(he.action) && s_.keeper_claims) return true;
  }
  return false;
}
}  // namespace

bool may_take_ball(const TakingSituation& s) {
  const Taking t(s);
  if (!t.is_his_turn() || t.waits() || t.is_on_goal() || t.others_take_it()) return false;
  const int32_t owner = s.board.owner;
  return !is_player(owner) || owner == s.player ||
         takes_without_tackle({.board = s.board, .tackling = s.tackling, .trapping = s.trapping, .player = s.player, .opponent = owner, .opponent_ball_use = s.owner_ball_use, .soonest_trap = s.soonest});
}

}  // namespace pes::match
