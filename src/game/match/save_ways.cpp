#include "match/save_ways.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "match/action_groups.h"
#include "match/body_height.h"
#include "math/ramp.h"

namespace pes::match {

using math::ramp_up;
using math::turn;

namespace {
constexpr int32_t kPenaltyKick = 6;       // SaveSituation::restart
float turned_by(float a, float b) { return std::fabs(turn(a, b)); }
}  // namespace

KeeperWays::KeeperWays(const SaveSituation& situation, const SaveJudgeView& look, const SaveDecisionView& decision, bool picks_up, KickTrial kick)
    : s(situation), v(look), d(decision), b(look.board), he(b.players.at(static_cast<size_t>(look.player))), opponents(b.others_of(look.player)), rate(static_cast<int32_t>(s.rate)),
      first(static_cast<int32_t>(s.rate / 6.0f - 1.0f)), last(static_cast<int32_t>(s.rate * 1.1f)), to_ball(math::wrapped_degrees(s.from_ball + 180.0f)),
      picks_up_(picks_up), kick_(std::move(kick)) {}

float KeeperWays::off(float way) const { return turned_by(s.facing, way); }
float KeeperWays::ability_34(float from) const { return ramp_up(static_cast<float>(s.ability_34), from, 99.0f); }

SaveSituation KeeperWays::without_order() const {
  SaveSituation of = s;
  static_cast<SaveOrder&>(of) = {};
  return of;
}

SaveTrial KeeperWays::ask(SaveSituation& of, SaveKind kind, int32_t n) const {
  of.kind = kind, of.meets = ball(n), of.until = n - 1, of.seen = seen_ball(v.sight, ball(n));
  return try_save(of, v.trial);
}

const SavePlan& KeeperWays::plan(int32_t until, bool thorough) {
  if (!plan_) {
    SaveJudgeView look = v;
    look.last = until, look.thorough = thorough;
    plan_ = judge_saves(s, look);
  }
  return *plan_;
}

SaveWays::Later KeeperWays::later_catch(int32_t waits, int32_t until, bool) { return judge_later_catch(s, v, goes_on(s, v, waits), waits, until); }
SaveWays::Way KeeperWays::tackles() { return judge_tackle(s, v); }

bool KeeperWays::catches_fast(int32_t frame) {
  if (const float kmh = kmh_at(frame); kmh > 80.0f || kmh < 60.0f) return false;
  const Vec3& there = ball(frame);
  if (level(he.place, there) < 0.7f && below_reach(there) && off(direction(he.place, there)) < 30.0f) return false;
  return static_cast<float>(b.frame % 100) <= 20.0f - ability_34(40.0f) * 100.0f * 19.0f / 100.0f;   // the match's counter, no random number
}

bool KeeperWays::keeps_hold(int32_t frame) {
  const auto after = static_cast<float>(frame);
  if (after > opponents[0].frames) {
    if (!is_player(opponents[0].player)) return true;
    const BoardPlayer& o = b.players[static_cast<size_t>(opponents[0].player)];
    if (!sends_ball(o.action) || ((!o.touched || level_squared(o.place, he.place) <= 3.0f) && o.before_touch())) return false;
  }
  const float way = direction(he.place, ball(frame));
  const Vec3 own = plus(he.place, after, he.step);
  return std::ranges::count_if(b.opponents_of(v.player), [&](const BoardPlayer& o) {
    const Vec3 his = plus(o.place, after, o.step);
    const float squared = level_squared(own, his);
    return squared > 0.0f && squared < 9.0f && angle(way, direction(own, his)) <= 65.0f;
  }) < 2;
}

SaveWays::Timing KeeperWays::timing(int32_t frame) {
  frame = std::clamp(frame, 0, BallPath::kPoints - 1);
  const Vec3& there = ball(frame);
  const float kmh = kmh_at(frame), sure = ability_34(0.0f) * 100.0f, far = level(he.place, s.touch_place);
  const float most = (ramp_up(far, 0.0f, 20.0f) * 100.0f * 20.0f / 100.0f + 70.0f - 60.0f) * sure / 100.0f + 60.0f;
  float easier = 1.0f;   // it comes straight at him
  if (turned_by(math::direction_degrees(s.ball.step(frame, s.rate)), s.from_ball) < 5.0f && below_reach(there)) {
    if (far > 30.0f && off(to_ball) < 12.0f) easier = 1.2f;
    else if (off(to_ball) < 8.0f) easier = 1.1f;
  }
  if (kmh_from(math::length(step_if_moves(he.step, he.gait, s.rate)), s.rate) > 2.0f && !saves_or_picks_up(he.action)) {   // he runs aside, away from it
    const float runs = math::direction_degrees(he.step), way = direction(he.place, there), aside = turn(s.facing, runs);
    if (turn(s.facing, way) * aside < 0.0f && std::fabs(aside) > 70.0f && std::fabs(aside) < 110.0f && turned_by(runs, way) > 155.0f) return {KeeperTask::deflects, 0};
  }
  if (!v.own_touch_last) {   // since the shot he has had no time to get ready for more
    const float slow = s.rate * 0.5f;
    for (const int32_t time : {static_cast<int32_t>(s.rate * ((s.constants.reacts_after + s.constants.reacts_after) / 3.0f) + 0.5f), static_cast<int32_t>((s.rate * 0.25f - slow) * sure / 100.0f + slow)}) {
      if (s.since_touch < time) return {KeeperTask::deflects, time - s.since_touch};
    }
  }
  if (easier * most > kmh) return {KeeperTask::catches, 0};
  return {sure * 30.0f / 100.0f + 80.0f <= kmh ? KeeperTask::deflects : KeeperTask::punches, 0};
}

SaveWays::Snap KeeperWays::snaps(bool passes) {
  if (snap_) return *snap_;
  Snap& out = snap_.emplace();
  if (passes && !v.own_touch_last) return out;
  if (s.nearest_opponent.value_or(-1.0f) < 13.0f) return out;
  SaveSituation of = without_order();
  for (int32_t n = first; n < last; ++n) {
    const float x = std::fabs(ball(n).x);
    if (b.pitch.penalty_area_x + 1.0f > x || std::fabs(ball(n).z) > b.pitch.penalty_area_half_width) continue;
    if (x > b.pitch.goal.line - 0.5f) break;
    const SaveTrial trial = ask(of, SaveKind::snaps_under, n);
    if (trial.can) {
      out.can = true, out.frame = n, out.reach = trial.wanted.reach;
      break;
    }
    if (trial.why_not == 2 || trial.ball.z < -1.0f) break;
    if (trial.why_not == 0 && trial.spare > 0) {
      out.frame = trial.spare;
      break;
    }
  }
  return out;
}

SaveWays::Way KeeperWays::scoops_loose() {
  constexpr int32_t kAtOnce = 1511;   // a movement
  if (!is_player(b.owner) || side_of(b.owner) == side_of(v.player) || !d.may_handle || !d.may_pick_up) return {};
  const BoardPlayer& other = b.players[static_cast<size_t>(b.owner)];
  if (kicks_in_play(other.action) && other.touch - rate / 6 < other.played) return {};
  const float frames = opponents[0].frames;
  const bool hurry = s.since_touch > static_cast<int32_t>(s.rate * 0.4f) && s.rate / 3.0f >= frames;
  SaveSituation of = without_order();
  of.more_ways = true, of.low_parry = static_cast<float>(rate) > frames;
  for (int32_t n = first; n < rate / 2; ++n) {
    const SaveTrial trial = ask(of, SaveKind::scoops_out, n);
    if (trial.can && (!hurry || trial.clip == kAtOnce) && trial.wanted.depth != 2 && static_cast<float>(n) < frames) return {true, n};
  }
  return {};
}

bool KeeperWays::sees_off(bool late, int32_t frame) {
  constexpr int32_t kAction67 = 67;
  constexpr float kFar = 9.0f, kPerSecond = 32.7f;   // the second: of the table 0x1434A2E14, meaning not established
  const GoalFrame& goal = b.pitch.goal;
  const auto rounded = [&](float seconds) { return static_cast<int32_t>(s.rate * seconds + 0.5f); };
  if (he.action == kAction67) return false;
  const bool soon = late && frame < rounded(0.18f);
  const float out = v.sight.attack_side == 1.0f ? 90.0f : 270.0f, front = angle(s.facing, out);
  const bool turned_back = angle(s.facing, to_ball) >= 10.0f && front > 135.0f;   // faces his goal
  if (!turned_back && (front > (angle(s.facing, to_ball) < 10.0f ? 60.0f : 40.0f) || turned_by(out, to_ball) > 90.0f)) return false;
  if (saves_or_picks_up(he.action) || (v.asked_gait == 4 && !turned_back)) return false;
  const float x = std::fabs(he.place.x), aside = std::fabs(he.place.z);
  if ((x > goal.line && goal.half_width > aside) || b.pitch.goal_area_x > x || aside > b.pitch.goal_area_half_width) return false;

  const float kmh = kmh_at(0), room = kmh < 50.0f ? 0.5f : 1.0f, size = static_cast<float>(he.height_cm) * 0.01f * 100.0f / 180.0f;
  const float flight = turned_by(out + 180.0f, math::direction_degrees(s.ball.velocity));
  const float radius = std::clamp((flight - 60.0f) / 30.0f, 0.0f, 1.0f) * 5.0f + 5.0f;
  bool near = false;
  Vec3 crosses;            // where it comes to his goal line
  int32_t crosses_at = 250, n = 0;
  for (const int32_t until = rounded(0.6f);; ++n) {
    if (n >= until) return false;
    const Vec3 &there = ball(n), his = plus(he.place, static_cast<float>(n), he.step);
    if (turned_by(to_ball, direction(his, there)) > 60.0f) {
      const float far = level(his, there);
      if (far < 2.85f || (n >= rounded(0.37f) && far < 3.3f)) near = true;
      if (far < 2.5f && room + goal.height > there.y && (far <= size * 1.55f || there.y <= kBodyHeights[11] * size)) return false;
    }
    if (goal.line > std::fabs(there.x)) continue;
    if (crosses.x == 0.0f) {
      crosses = there, crosses_at = n;
      if (there.y > goal.height + 0.2f && rounded(0.5f) <= n) return false;
    }
    if (n < rounded(soon ? 0.18f : 0.24f) || std::fabs(his.x) > std::fabs(there.x)) continue;
    const bool taken = std::ranges::any_of(b.opponents_of(v.player), [&](const BoardPlayer& o) { return level_squared(there, o.place) < radius * radius; });
    if (!taken) break;
  }
  for (const auto& side : b.arrivals) if (static_cast<int32_t>(side[0].frames) < crosses_at + rate / 3) return false;
  const float z = std::fabs(crosses.z), y = std::fabs(crosses.y);
  if (goal.post_thickness + kBallRadius > std::fabs(z - goal.half_width)) return false;
  if (std::abs(static_cast<int32_t>(s.animation.info.turns.at(he.clip).angle)) > 60) return false;
  const float across = std::fabs(he.place.z - crosses.z);
  if (turned_back) {
    const float own = kmh_from(math::length(he.expected), s.rate), wide = goal.half_width + kBallRadius * 4.0f;
    if (goal.half_width - kBallRadius * 4.0f >= z && goal.height - kBallRadius * 4.0f >= y && kmh > 20.0f && own > 16.0f) return true;
    return z >= wide && aside >= wide && across < 5.0f && own > 16.0f;
  }
  if (goal.half_width + kBallRadius * 2.0f >= z && z >= goal.half_width - kBallRadius * 10.0f && goal.height - kBallRadius * 2.0f >= y && !near && kmh > 50.0f) {   // into the corner, out of his reach
    if (across > static_cast<float>(n) * (100.0f / (s.rate * kPerSecond)) * 0.25f + 2.2f && x > goal.line - 3.5f && n <= rate / 3) return true;
  }
  const Vec3 gap = crosses - he.place;
  const float squared = gap.y * gap.y + gap.x * gap.x + gap.z * gap.z;
  const bool beside = goal.half_width + kFar >= z && goal.height + 1.0f >= y;
  if (beside && z >= goal.half_width + 1.0f && squared > 6.25f) return true;
  if (y > goal.height + goal.bar_thickness - kBallRadius) return goal.height + room + 1.0f >= y;
  return s.restart == kPenaltyKick && beside && squared > 5.76f;
}

}  // namespace pes::match
