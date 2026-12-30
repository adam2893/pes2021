#include "match/save_clear.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/body_height.h"
#include "match/kick_choice.h"
#include "match/next_play.h"

namespace pes::match {
namespace {

constexpr int32_t kStays = 2, kGetsPass = 5;              // BoardPlayer::work
constexpr int32_t kAwkward = 13;                          // SaveSituation::touch_kind: the ball has met somebody (which way of it is not established)
constexpr float kNever = 250.0f;                          // Arrival::frames
constexpr float kOnLine = 3 * kBallRadius;                // metres
constexpr bool passed(int32_t kind) { return (kind >= 1 && kind <= 3) || kind == 16; }

class Clearing {
 public:
  Clearing(const SaveSituation& situation, const SaveJudgeView& view, const KickTrial& trial)
      : s(situation), v(view), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), rival(b.others_of(view.player)[0]), kick(trial), side(side_of(view.player)),
        rate(static_cast<int32_t>(s.rate)), attack(v.sight.attack_side), home_way(attack > 0.0f ? 270.0f : 90.0f), kmh(kmh_from(math::length(he.expected), s.rate)) {}

  SaveWays::Clearance clears(const SaveDecisionView& d, const Beaten& beaten, int32_t last) const;
  bool makeshift() const;

 private:
  using Clearance = SaveWays::Clearance;
  Clearance outside(const Vec3& meets, bool goes_on) const;
  Clearance in_area(const Vec3& meets, bool goes_on, const Beaten& beaten, bool may_handle) const;
  Clearance on_line(const Vec3& meets, const SaveDecisionView& d, const Beaten& beaten, int32_t last) const;
  bool in_penalty_area(const Vec3& at) const { return std::fabs(at.x) >= b.pitch.penalty_area_x && std::fabs(at.z) <= b.pitch.penalty_area_half_width; }
  bool at_edge(const Vec3& at, float deep) const { return b.pitch.penalty_area_x + deep > std::fabs(at.x) || std::fabs(at.z) > b.pitch.penalty_area_half_width - 1.8f; }
  bool left_to_mate(float rival_frames) const;
  bool someone_between(const Vec3& there) const;
  std::optional<int32_t> tries(bool dives) const { return kick(clearing_kick(direction(he.place, ball(0)), dives)); }

  const Vec3& ball(int32_t n) const { return b.ball.point(n).position; }
  const BoardPlayer& man(int32_t player) const { return b.players[static_cast<size_t>(player)]; }
  bool own(int32_t player) const { return is_player(player) && side_of(player) == side; }
  float height_of(size_t part) const { return kBodyHeights[part] * (static_cast<float>(he.height_cm) / 180.0f); }
  static Vec3 then(const BoardPlayer& p, float frames) { return plus(p.place, frames, p.step); }

  const SaveSituation& s;
  const SaveJudgeView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const Arrival& rival;        // the first of the opponents at the ball
  const KickTrial& kick;
  const int32_t side, rate;
  const float attack, home_way, kmh;   // home_way: to his own goal line
};

// Nobody has it, one of his own side is expected to, and the opponents are far away.
bool Clearing::left_to_mate(float rival_frames) const {
  if (is_player(b.owner) || b.next == v.player || !own(b.next)) return false;
  float nearest = level_squared(b.opponents_of(v.player)[0].place, ball(0));
  for (const BoardPlayer& o : b.opponents_of(v.player)) nearest = std::min(nearest, level_squared(o.place, ball(0)));
  return nearest > 25.0f && rival_frames > static_cast<float>(3 * rate);
}

// 0x140A4F890
bool Clearing::someone_between(const Vec3& there) const {
  const float far = level(he.place, there), way = far == 0.0f ? 0.0f : direction(he.place, there);
  const auto& others = b.opponents_of(v.player);
  return std::any_of(others.begin(), others.end(), [&](const BoardPlayer& o) {
    const Vec3 at = math::turned(o.place - he.place, -way);
    return std::fabs(at.x) < 0.5f && at.z > 0.0f && at.z < far;
  });
}

SaveWays::Clearance Clearing::outside(const Vec3& meets, bool goes_on) const {
  if (own(b.owner) || !is_player(rival.player)) return {};
  const auto soon = static_cast<float>(he.soon);
  const float far = level_squared(meets, then(man(rival.player), soon));
  const bool near = far < 25.0f;
  if (!near && (far > 324.0f || soon > s.rate * 0.33f + rival.frames || rival.frames > s.rate * 3.9f)) return {};
  if (!near && s.special && rival.frames > s.rate * 3.0f) return {};
  if (!goes_on && frames_to_pass(b.ball, he.aim) > 2 * rate / 3) return {};
  return {true, near ? height_of(3) > ball(rate / 3).y : soon > rival.frames};
}

// But not in the goal area.
SaveWays::Clearance Clearing::in_area(const Vec3& meets, bool goes_on, const Beaten& beaten, bool may_handle) const {
  if (left_to_mate(rival.frames) || (own(b.owner) && !goes_on)) return {};
  const auto soon = static_cast<float>(he.soon);
  if (at_edge(meets, 1.6f)) return {soon <= rival.frames && rival.frames <= s.rate * 3.5f && kmh >= 8.0f, false};
  if (!is_player(rival.player)) return {};
  const BoardPlayer& o = man(rival.player);
  float time = rival.frames;   // until the opponent plays it
  if (o.touch != 0 && at_the_ball(o.action)) time = o.before_touch() ? static_cast<float>(o.rest()) : time;
  else if (beaten.is) time = static_cast<float>(beaten.from);
  if (s.rate * 0.33f > time || (time > s.rate * 0.525f && (may_handle || level_squared(he.aim, then(o, soon)) > 20.25f))) return {};
  const Vec3& there = ball(static_cast<int32_t>(s.rate * 0.33f));
  if ((there.y > height_of(4) && may_handle) || level_squared(he.place, there) > 16.0f || someone_between(there)) return {};
  const std::optional<int32_t> frames = tries(false);
  return {frames && static_cast<float>(*frames) + s.rate * 0.1f <= time, there.y <= 0.5f};
}

SaveWays::Clearance Clearing::on_line(const Vec3& meets, const SaveDecisionView& d, const Beaten& beaten, int32_t last) const {
  const GoalFrame& goal = b.pitch.goal;
  const auto soon = static_cast<float>(he.soon);
  int32_t passes = 0;          // the first frame in which the ball is at his body
  for (int32_t n = 1; n < rate && n <= last && passes == 0; ++n) if (level(then(he, static_cast<float>(n)), ball(n)) < 0.8f) passes = n;
  const Vec3& now = ball(0);
  const bool to_goal = goal.half_width > std::fabs(now.z) && s.rate * 0.5f > soon, on_line = std::fabs(now.x) + kOnLine > goal.line;
  if (!(to_goal && on_line) && (static_cast<float>(last) > s.rate * 1.8f || last >= BallPath::kPoints || goal.line - 0.5f > std::fabs(ball(last).x)) && (passes == 0 || last <= passes)) return {};
  if (s.since_touch < static_cast<int32_t>(s.rate * 0.25f + 0.5f) && v.asked_gait >= 3) {
    const float across = angle(math::direction_degrees(he.expected), s.from_ball + 180.0f);
    if (across > 80.0f && across < 120.0f) return {};
  }
  bool ahead = false, late = false;
  if (d.may_handle) {
    const float time = beaten.is && !is_player(b.owner) ? static_cast<float>(beaten.from) : rival.frames;
    if (time >= kNever || (beaten.is && beaten.from < rate / 3)) return {};
    const Vec3& there = ball(static_cast<int32_t>(time));
    if (!v.own_touch_last && (std::fabs(there.x) > goal.line + 0.4f || time > static_cast<float>(last))) return {};
    if (!own(b.owner) || b.owner == v.player) {
      ahead = angle(he.facing, home_way) < 93.0f && std::fabs(meets.x) > goal.line - 1.5f && height_of(3) > ball(rate / 3).y;
      if (!ahead && (s.rate * 0.5f <= time || height_of(2) <= meets.y || height_of(2) <= there.y || s.touch_kind != kAwkward)) return {};
      late = !ahead;
    }
  }
  if (passed(s.touch_kind) && d.meant_for == v.player) return {};

  const Vec3 &after = ball(rate), &later = ball(2 * rate);
  const float deep = -(attack * later.x);
  float margin = d.may_handle ? 0.0f : 1.0f;
  if (to_goal && on_line) margin = kBallRadius;
  if (to_goal && std::fabs(goal.half_width - std::fabs(meets.z)) < kOnLine) margin = 2 * kBallRadius;
  if (!late && goal.line - margin > deep && s.rate * 1.1f <= rival.frames && passes == 0) return {};
  if (deep > goal.line + 1.0f && later.y > 2.0f) return {};
  if (own(b.owner)) {
    const BoardPlayer& o = man(b.owner);
    const auto frames = static_cast<int32_t>(b.frames_of(b.owner));
    const bool carries_home = angle(o.facing, home_way) < 45.0f && s.rate * 1.6f > rival.frames && !sends_ball(o.action);   // under pressure
    if (!carries_home && (frames >= BallPath::kPoints || std::fabs(ball(frames).x) <= goal.line)) return {passes != 0 && frames > passes, ahead};
  } else if (std::fabs(later.z) > goal.half_width && std::fabs(after.z) > goal.half_width + 4 * kBallRadius) {
    const int32_t row = is_player(b.owner) && man(b.owner).action == 18 ? man(b.owner).row : -1;
    if (row == 26 || row == 91 || row == 92 || row == 127 || row == 128) return {};
    if (rival.frames < kNever && std::min(level_squared(he.place, ball(static_cast<int32_t>(rival.frames))), level_squared(he.place, after)) > 9.0f) return {};
  }
  return {true, ahead};
}

SaveWays::Clearance Clearing::clears(const SaveDecisionView& d, const Beaten& beaten, int32_t last) const {
  const auto soon = static_cast<float>(he.soon);
  if (soon > s.rate * 1.5f || (d.steered && (he.work == kGetsPass || he.work == kStays)) || d.from_ball_squared > 64.0f) return {};
  const Vec3& meets = ball(he.soon);
  if (level_squared(meets, then(he, soon)) > 64.0f || he.action == 8 || he.action == 61 || he.action == 69 || meets.x * attack > -5.0f) return {};
  const bool goes_on = d.kept_work == static_cast<int32_t>(KeeperTask::clears);
  if (!in_penalty_area(meets)) return outside(meets, goes_on);
  return -(meets.x * attack) <= b.pitch.goal_area_x ? in_area(meets, goes_on, beaten, d.may_handle) : on_line(meets, d, beaten, last);
}

bool Clearing::makeshift() const {
  const float soon = b.frames_of(v.player);
  if (soon > s.rate * 2.0f || level_squared(he.place, ball(0)) > 16.0f) return false;
  const Vec3& meets = ball(static_cast<int32_t>(soon));
  if (level_squared(meets, then(he, static_cast<float>(static_cast<int32_t>(soon)))) > 16.0f || angle(math::wrapped_degrees(home_way + 180.0f), he.facing) > 90.0f || meets.x * attack > -5.0f) return false;
  const float time = is_player(rival.player) && man(rival.player).before_touch() ? static_cast<float>(man(rival.player).rest()) : rival.frames;
  if (own(b.owner)) return false;
  if (!in_penalty_area(meets)) {
    if (soon > time || time > s.rate * 3.0f || frames_to_pass(b.ball, he.aim) > 2 * rate / 3) return false;
  } else {
    if (-(meets.x * attack) > b.pitch.goal_area_x || left_to_mate(time)) return false;
    if (at_edge(meets, 1.8f)) {
      if (s.rate * 0.1f > time || time > s.rate * 2.2f || kmh < 8.0f) return false;
    } else {
      const Vec3& there = ball(static_cast<int32_t>(s.rate * 0.24f));
      if (s.rate * 0.1f + s.rate * 0.24f > time || time > s.rate * 0.525f || there.y > 0.5f || level_squared(he.place, there) > 16.0f) return false;
    }
  }
  const std::optional<int32_t> frames = tries(true);
  return frames && static_cast<float>(*frames) <= time;
}

}  // namespace

KickOrder clearing_kick(float direction, bool dives) {
  KickOrder order{.action = dives ? kGroundPass : kAirPass, .aim_kind = kAimClearance, .dives = dives};
  order.command.direction = direction, order.command.power = 1.0f, order.command.wish.receiver = kNoPlayer;
  return order;
}

SaveWays::Clearance judge_clearance(const SaveSituation& s, const SaveJudgeView& v, const SaveDecisionView& d, const Beaten& beaten, int32_t last, const KickTrial& kick) {
  return Clearing(s, v, kick).clears(d, beaten, last);
}
bool judge_makeshift(const SaveSituation& s, const SaveJudgeView& v, const KickTrial& kick) { return Clearing(s, v, kick).makeshift(); }

}  // namespace pes::match
