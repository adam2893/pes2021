#include "match/keeper_mind.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kShot = 5, kFreeKick = 5, kPenalty = 6;   // a kind of touch; kinds of restart
constexpr int32_t kLoftedPass = 10, kKick54 = 54, kBlockLateAction = 71;

class Mind {
 public:
  Mind(const KeeperMindView& view, KeeperPlans& asked, KeeperMemory& memory, KeeperDecision& decision)
      : v(view), b(view.asks.board), he(b.players.at(static_cast<size_t>(view.asks.player))), plans(asked), m(memory), d(decision), rate(static_cast<int32_t>(b.rate)),
        skill(math::ramp_up(static_cast<float>(view.ability_22), 50.0f, 99.0f)), reacts(view.asks.reaction != 0 ? view.asks.reaction : view.touch.frame == b.frame) {}

  void decide() {
    d.task = KeeperTask::none;
    m.only_low = m.only_high = m.holds_line = false;
    if ((he.place.x >= 0.0f) != (ball(0).x >= 0.0f)) return;
    d.beaten = false, d.beaten_from = 0;
    if (v.asks.reaction != 0) {
      m.one_height = v.asks.reaction + rate / 24;
    } else if (m.one_height > 0) {
      --m.one_height;
      m.only_low = v.stands == 4, m.only_high = v.stands == 5 || v.stands == 6;
    }
    m.holds_line = v.touch.kind == kShot && (shot_dips(v) || (v.touch.marks & 0x2A000) != 0);

    if (v.asks.steered && v.asks.bound) return settle();
    if (v.comes_at_once && !v.asks.steered) {
      d.task = KeeperTask::presses;
      if (v.touch.restart != kFreeKick) return settle();
    } else {
      if (he.work == static_cast<int32_t>(KeeperTask::gets_pass) || (v.touch.side == side_of(v.asks.player) && passed_to_him())) return settle();
      if (v.no_steps || v.touch.restart == kPenalty || (b.phase == 3 && v.restarts == kPenalty)) {
        plans.at_penalty(d);
        if (d.task == KeeperTask::saving_move) plans.plan_run(m.run);
        return;
      }
    }
    if (!may_run() || !shot_at_goal()) return settle();
    run();
  }

 private:
  const KeeperMindView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  KeeperPlans& plans;
  KeeperMemory& m;
  KeeperDecision& d;
  const int32_t rate;
  const float skill;                         // 0 to 1
  const int32_t reacts;                      // match frames before he may react, or 1 in the frame of a touch

  const Vec3& ball(int32_t n) const { return b.ball.point(n).position; }
  bool in_work(KeeperTask task) const { return he.work == static_cast<int32_t>(task); }
  bool in_run() const { return in_work(KeeperTask::saving_move) || m.run.begun; }
  bool in_area(const Vec3& at) const { return !(b.pitch.penalty_area_x > std::fabs(at.x) || std::fabs(at.z) > b.pitch.penalty_area_half_width); }
  bool passed_to_him() const { return ((v.touch.kind >= 1 && v.touch.kind <= 3) || v.touch.kind == 16) && v.touch.meant_for == v.asks.player; }
  bool at_once() const { return does_at_once(v, d.task); }

  bool may_run() {
    const GoalFrame& goal = b.pitch.goal;
    if (in_work(KeeperTask::deflects) || in_work(KeeperTask::blocks) || in_work(KeeperTask::snaps_under) || !v.asks.may_handle || saves_or_picks_up(he.action) || is_player(b.owner) || reacts > 1) return false;
    if (goal.line < std::fabs(ball(0).x) || std::fabs(ball(BallPath::kPoints - 1).x) <= goal.line) return false;
    if (std::fabs(he.place.x) <= b.pitch.penalty_area_x || b.pitch.penalty_area_half_width <= std::fabs(he.place.z)) return false;
    return !plans.others_first() || (v.touch.restart == kFreeKick && std::fabs(v.touch.place.x) > 20.0f);
  }

  // The ball comes over his line near enough to the goal, before the first opponent has it. How near is enough grows with what he lacks in ability.
  bool shot_at_goal() const {
    const GoalFrame& goal = b.pitch.goal;
    const int32_t until = static_cast<int32_t>(b.others_of(v.asks.player)[0].frames) + (in_run() ? rate / 10 : 0);
    const float beside = 3.0f - skill * 1.5f;
    for (int32_t n = 1; n <= until && n < BallPath::kPoints; ++n) {
      const Vec3& at = ball(n);
      if (goal.line <= std::fabs(at.x)) return !(std::fabs(at.z) > beside + goal.half_width || std::fabs(at.y) > (goal.height + 0.5f) + beside * 0.5f);
    }
    return false;
  }

  bool has_time() const { return static_cast<int32_t>((b.rate * m.run.waits) / 48.0f) > 0; }
  void lets_time_pass() { m.run.waits = m.run.waits - 48.0f / b.rate; }

  void run() {
    if (v.ability_22 < 50 && reacts != 0 && !in_work(KeeperTask::saving_move)) {
      plans.choose(d);
      if (!at_once()) d.task = KeeperTask::none;
      return;
    }
    const bool before = in_run();
    plans.plan_run(m.run);
    if (!before) {
      plans.choose(d);
      if (at_once() || (d.task != KeeperTask::none && reacts == 0)) return;
      if (!has_time()) return settle();
      m.run.begun = true, lets_time_pass();
      if (in_work(KeeperTask::presses)) plans.comes_out(d, m);
      return;
    }
    m.run.begun = false, d.task = KeeperTask::saving_move;
    plans.choose(d);
    if (at_once() || !(d.task == KeeperTask::none || d.task == KeeperTask::saving_move || reacts != 0)) return;
    d.task = KeeperTask::saving_move;
    if (has_time()) return lets_time_pass();
    if (reacts == 0) settle();
  }

  void settle() {
    m.run.begun = false;
    if (v.busy) return;
    if (reacts != 0) {
      plans.choose(d);
      if (!at_once() && !(v.comes_at_once && !v.asks.steered && d.task == KeeperTask::presses)) d.task = KeeperTask::none;
      return;
    }
    if (d.task != KeeperTask::presses && shot_is_near()) d.task = KeeperTask::ready;
    if (b.phase == 1 || b.phase == 2) plans.choose(d);
    if (b.phase != 1) return;
    plans.comes_out(d, m);
    if (d.task != KeeperTask::presses) {
      m.comes_out = false;
    } else if (!v.asks.may_handle || !in_area(he.meets_ball)) {
      d.task = passed_to_him() ? KeeperTask::gets_pass : KeeperTask::presses_outside;
    }
  }

  // Who may shoot: who has the ball, or is about to have it.
  int32_t shooter() const {
    if (v.restarts == kFreeKick) return v.taker;
    if (is_player(b.owner) || v.touch.kind == kShot || !(level_squared(b.next_place, he.place) > 9.0f) || !(level_squared(b.next_place, he.aim) > 1.0f)) return b.owner;
    if (is_player(b.next)) return b.next;
    const auto opponents = b.opponents_of(v.asks.player);
    const auto nearest = std::ranges::min_element(opponents, {}, [&](const BoardPlayer& o) { return level_squared(o.place, ball(0)); });
    return static_cast<int32_t>(nearest - opponents.begin()) + (side_of(v.asks.player) == 0 ? 11 : 0);
  }

  // An opponent before the goal is about to kick, and he stands where he should: he gets ready for the shot.
  bool shot_is_near() const {
    const int32_t player = shooter();
    if (!v.keeps_goal || !is_player(player) || side_of(player) == side_of(v.asks.player)) return false;
    const BoardPlayer& o = b.players[static_cast<size_t>(player)];
    const Vec3 own_goal{-v.attack_side * b.pitch.goal.line, 0.0f, 0.0f};
    const float out = v.attack_side == 1.0f ? 90.0f : 270.0f;   // from his goal into the pitch
    const float far = level(o.place, own_goal);
    if (!kicks_in_play(o.action) && o.action != kKick54) return false;
    if (o.action != kLoftedPass) {
      const float to_goal = math::wrapped_degrees(direction(own_goal, o.place) + 180.0f);
      if (far > 15.0f || angle(to_goal, o.facing) > 45.0f || std::fabs(turn_between(to_goal, out + 180.0f)) > 45.0f) return false;
    }
    if ((far > 20.0f && level(he.place, own_goal) > 7.0f) || std::fabs(he.place.x) > b.pitch.goal.line) return false;
    const int32_t left = o.touch - o.played;
    const int32_t most = static_cast<int32_t>(b.rate * (skill - 1.0f)) / -8 + (27 * rate / 48 - rate / 8);
    if (left < 0 || left < static_cast<int32_t>(b.rate / 6.0f) || left > most) return false;

    const Vec3& there = ball(left);
    const float way = direction(he.place, there), from_aim = level(he.place, he.aim), squared = v.asks.from_ball_squared;
    const float least = in_work(KeeperTask::presses) ? 7.5f : in_work(KeeperTask::keeps_place) && from_aim > 0.7f ? 9.5f : 6.5f;
    if (!(kBodyHeights[10] * (static_cast<float>(o.height_cm) / 180.0f) > there.y && squared > least * least && squared < 900.0f)) return false;
    if (!(angle(he.facing, way) < 50.0f && angle(v.trunk_facing, way) < 60.0f) || he.action == kBlockLateAction) return false;

    const float x = (b.pitch.goal.line + 1.0f) * -v.attack_side, post = b.pitch.goal.half_width;
    const float middle = direction(there, {x, 0.0f, 0.0f}), aside = std::fabs(turn_between(middle, out));
    const float wide = std::fabs(turn_between(direction(b.next_place, {x, 0.0f, post}), direction(b.next_place, {x, 0.0f, -post})));
    const float limit = std::min(10.0f, std::max(2.0f, wide / (math::ramp_up(aside, 90.0f, 160.0f) * 1.7f + 3.0f)));
    const auto covers = [&](const Vec3& place) { return limit > std::fabs(turn_between(direction(there, place), middle)); };
    return (covers(he.place) && squared < 225.0f) || (from_aim < 0.85f && covers(he.aim));
  }
};

}  // namespace

bool marked_to_dip(const KeeperMindView& v) { return v.touch.kind == kShot && (v.touch.marks >> 12 & 1) != 0 && v.asks.board.ball.bounces.frames[0] != 0; }
bool shot_dips(const KeeperMindView& v) {
  const MatchBoard& b = v.asks.board;
  const BoardPlayer& he = b.players.at(static_cast<size_t>(v.asks.player));
  if (v.touch.kind != kShot) return false;
  if (marked_to_dip(v)) return true;
  // One from above his waist that comes down a metre or two before him.
  if (v.touch.place.y < 1.0f || level_squared(he.place, v.touch.place) > 100.0f || kmh_from(length(b.ball.step(0, b.rate)), b.rate) < 30.0f) return false;
  for (int32_t n = 0; n < BallPath::kPoints; ++n) {
    const Vec3& at = b.ball.point(n).position;
    if (!(at.y < 0.11868593f)) continue;
    const float far = level_squared(at, he.place);
    return !(far > 4.0f || far < 1.0f) && std::fabs(turn_between(he.facing, direction(he.place, at))) <= 80.0f;
  }
  return false;
}
bool does_at_once(const KeeperMindView& v, KeeperTask task) { return task == KeeperTask::blocks || task == KeeperTask::blocks_late || task == KeeperTask::sees_off || v.touch.his; }
void decide_keeper(const KeeperMindView& v, KeeperPlans& plans, KeeperMemory& m, KeeperDecision& d) { Mind(v, plans, m, d).decide(); }

}  // namespace pes::match
