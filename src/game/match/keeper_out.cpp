#include "match/keeper_out.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/high_ball.h"
#include "match/next_play.h"
#include "match/player_move_rules.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

constexpr int32_t kRunsWithBall = 4, kTraps = 7, kShoots = 10;   // BoardPlayer::action
constexpr int32_t kCorner = 4;                                                  // KeeperMindView::touch.restart
constexpr int32_t kLast = BallPath::kPoints - 1;
constexpr float kKnown = BallPath::kPoints;                                     // frames for which the path is known

float off(float from, float to) { return std::fabs(turn_between(from, to)); }

class Leaving {
 public:
  Leaving(const KeeperOutView& view, const KeeperDecision& decision, KeeperMemory& memory)
      : v(view), b(view.mind.asks.board), he(b.players.at(static_cast<size_t>(view.mind.asks.player))), pitch(b.pitch), m(memory), d(decision), own(static_cast<size_t>(side_of(view.mind.asks.player))),
        rate(b.rate), out(goes_on()) {}

  bool goes(bool& weighed) {
    if (!is_player(b.owner)) return for_loose_ball(weighed);
    return side_of(b.owner) == side_of(v.mind.asks.player) ? for_mate() : for_opponent();
  }

 private:
  const BoardPlayer& player(int32_t p) const { return b.players[static_cast<size_t>(p)]; }
  const Vec3& ball(int32_t n = 0) const { return b.ball.point(n).position; }
  float ball_way() const { return math::direction_degrees(b.ball.step(0, rate)); }
  float to_him() const { return b.kept.from_ball[static_cast<size_t>(v.mind.asks.player)]; }
  Vec3 goal() const { return {-v.mind.attack_side * pitch.goal.line, 0.0f, 0.0f}; }
  bool he_is(int32_t p) const { return p == v.mind.asks.player; }

  // He is on his way out already. In the second frame after a touch of another player he thinks anew.
  bool goes_on() const {
    const auto& touches = v.history.touches;
    return (he.work == static_cast<int32_t>(KeeperTask::gets_pass) || he.work == static_cast<int32_t>(KeeperTask::presses_outside) || he.work == static_cast<int32_t>(KeeperTask::presses)) && m.comes_out != 0 &&
           !saves_or_picks_up(he.action) && he.action != kGetsReady && (v.mind.touch.frame + 2 != b.frame || touches[0].player == touches[1].player);
  }
  // He stands on the line from the ball to the middle of his goal.
  bool on_the_line() const { return angle(b.kept.from_goal(v.mind.asks.player, -v.mind.attack_side), b.kept.goal(-v.mind.attack_side).ball_way + 180.0f) <= 10.0f; }

  bool for_mate() const;
  bool for_opponent() const;
  bool before_shot(const BoardPlayer& o) const;
  bool for_loose_ball(bool& weighed);
  bool ball_goes_wide(float his, float mine, bool first) const;
  bool for_high_ball(float mine, float his, float lead, bool first, bool changed) const;
  bool in_time(float mine, float his, bool close, const Vec3& there) const;
  bool may_be_meant(const BoardPlayer& rival) const;

  const KeeperOutView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const PitchMeasures& pitch;
  KeeperMemory& m;
  const KeeperDecision& d;
  const size_t own;
  const float rate;
  const bool out;
};

// 0x1421153C0
bool Leaving::for_mate() const {
  if (std::sqrt(b.kept.goal(-v.mind.attack_side).ball_squared) > 14.0f || b.kept.squared[static_cast<size_t>(v.mind.asks.player)] > 90.25f) return false;
  // The original takes a man's number for his place in the list, so for the goalkeeper of the first eleven this is whoever is first.
  const auto listed = [&](int32_t p) { return b.arrivals[own][static_cast<size_t>(p % 11)].frames; };
  if (listed(b.owner) > rate * 0.4f + listed(v.mind.asks.player)) return false;
  return off(ball_way(), to_him()) <= 30.0f && on_the_line();
}

// The kick of an opponent is still to come: he closes the angle when he stands well for it.
bool Leaving::before_shot(const BoardPlayer& o) const {
  if (!o.before_touch() || level_squared(he.place, ball(o.touch - o.played)) > 36.0f) return false;
  if (!out && !(off(math::direction_degrees(he.expected), math::direction_degrees(o.expected)) > 15.0f)) return false;
  return off(ball_way(), to_him()) <= (out ? 40.0f : 30.0f) && on_the_line();
}

// 0x142115620
bool Leaving::for_opponent() const {
  if (!v.alone) return false;
  const BoardPlayer& o = player(b.owner);
  const float ability = static_cast<float>(v.mind.gk_awareness), more = out ? 10.0f : 0.0f;
  if (o.action == kShoots) return before_shot(o);
  const bool traps_near = o.action == kTraps && b.kept.squared[static_cast<size_t>(v.mind.asks.player)] <= 25.0f;
  if (kicks_in_play(o.action)) {
    // A pass that is about to go past him.
    const float share = math::ramp_up(ability, 40.0f, 99.0f) * 100.0f;
    const auto from = static_cast<uint16_t>(static_cast<int64_t>(between(0.0f, rate * 0.25f, share))), after = static_cast<uint16_t>(static_cast<int64_t>(between(rate * 0.5f, rate * 0.17f, share)));
    if (o.touch != 0 && o.before_touch() && o.rest() <= from && o.played > after && off(o.ball_way, to_him()) > 40.0f) return false;
  } else if (o.action != kTraps && off(ball_way(), to_him()) > more + 30.0f && (pitch.penalty_area_x > std::fabs(ball().x) || std::fabs(ball().z) > pitch.goal_area_x)) {
    return false;   // the last one compares with where the goal area begins, not with its width: so does the original
  }

  const float to_goal = direction(o.place, goal());
  const bool faces_goal = !(angle(o.facing, to_goal) > 120.0f) || off(math::direction_degrees(o.expected), to_goal) <= 120.0f;
  const float lacks = (1.0f - ability / 99.0f) * 10.0f, flat = v.goes_out ? 43.0f : 48.0f;
  const bool along = (to_goal > 0.0f && flat > to_goal) || (to_goal > 180.0f - flat && to_goal < 180.0f) || (to_goal > 180.0f && flat + 180.0f > to_goal) || (to_goal > 360.0f - flat && to_goal < 360.0f);
  const float wide = v.goes_out && !along ? pitch.penalty_area_half_width - 3.0f : (pitch.goal_area_half_width + pitch.goal.half_width) * 0.5f;

  const Arrival& first = b.others_of(v.mind.asks.player)[0];
  float his = first.player == b.owner ? static_cast<float>(o.soon) : first.frames;
  if (at_the_ball(o.action)) {
    if (o.touch != 0 && o.before_touch()) his = static_cast<float>(o.rest());
    else if (o.action == kRunsWithBall) his = b.frames_of(b.owner);
  }
  const float mine = static_cast<float>(he.run_frames), near = v.goes_out ? rate * 1.1f : rate;
  const bool there_first = his > mine || (his > near && rate * 0.3f > mine);
  bool has_time = false;
  if (!v.helped && !along && v.level / 100 >= 2) {
    const float least = between(near + near, near, math::ramp_up(mine, rate, rate * 2.0f) * 100.0f);
    has_time = his > (v.goes_out ? least * 0.25f : least);
  }

  const float from_goal = direction(goal(), he.place), far = level_squared(goal(), o.place) * 0.22f + (out ? 12.25f : 0.0f);
  const int32_t frames = static_cast<uint8_t>(static_cast<int32_t>(rate * 1.1f));
  for (int32_t n = 0; n < frames; ++n) {
    if (static_cast<float>(n) > his) return false;
    const Vec3& at = ball(n);
    const float aside = std::fabs(at.z);
    if (faces_goal ? !out && (!has_time || wide + 1.0f <= aside) && aside > wide : pitch.penalty_area_x + 3.0f > std::fabs(at.x) || aside > wide) continue;
    if (!there_first && !traps_near && !has_time && !(far > level_squared(he.place, at))) continue;
    if (there_first || (lacks + 10.0f + more > angle(he.facing, direction(he.place, at)) && lacks + 5.0f + more > off(from_goal, direction(goal(), at)))) return true;
  }
  return false;
}

// The other side has played it, and it will be out before the rival has it, but not in the goal: that is worth his while only when he has all the time in the world.
bool Leaving::ball_goes_wide(float his, float mine, bool first) const {
  Vec3 at = ball(his >= kKnown ? kLast : static_cast<int32_t>(his));
  if (his >= kKnown) at = plus(at, his - kKnown, b.ball.step(kLast, rate));
  if (std::fabs(at.x) <= (out ? 1.2f : 0.8f) + pitch.goal.line) return std::fabs(at.z) > pitch.half_width + 1.0f;
  const float from = std::fabs(ball().x);
  if (from >= pitch.goal.line + 3.0f) return true;
  const float until = std::fabs((pitch.goal.line + kBallRadius) - from) / std::fabs(b.ball.step(0, rate).x);
  const Vec3 crosses = until >= kKnown ? plus(ball(), until, b.ball.step(0, rate)) : ball(static_cast<int32_t>(until));
  const float aside = std::fabs(crosses.z);
  if (!(std::fabs(crosses.y) > pitch.goal.height + 1.5f) && !(aside > pitch.goal.half_width + 0.5f)) return false;
  if (!first) return true;
  const float later = (pitch.goal_area_half_width > aside ? rate * 4.0f * 0.5f : rate * 4.0f) + mine;
  return later > his || later > b.arrivals[own][1].frames;
}

bool Leaving::for_high_ball(float mine, float his, float lead, bool first, bool changed) const {
  const auto down = static_cast<float>(frames_down(b, v.mind.asks.player));
  const Vec3& meets = he.meets_ball;
  if (!v.mind.asks.may_handle) return false;
  if (!(out && rate * 3.0f > mine && !changed) && !(mine * 1.3f - lead <= down) && !(v.mind.touch.side == static_cast<int32_t>(own) && std::fabs(ball(kLast).x) > pitch.goal.line)) return false;
  if (!out && !(pitch.penalty_area_x + 1.0f < std::fabs(meets.x) && std::fabs(meets.z) <= pitch.penalty_area_half_width - 1.0f)) return false;
  if (!first && !out) {
    const float further = v.goes_out ? 1.0f : v.stays_near ? -1.0f : 0.0f, mate = b.arrivals[own][0].frames;
    const bool before_goal = std::fabs(meets.x) > pitch.goal_area_x - further && pitch.goal_area_half_width > std::fabs(meets.z);
    if (!before_goal && mine > mate && !((v.mind.touch.restart == kCorner ? rate * 0.6f : rate * 0.5f) + mine <= down)) return false;
  }
  return his + lead > mine || down > mine;
}

// He is there before the rival, or it is dangerous enough to try.
bool Leaving::in_time(float mine, float his, bool close, const Vec3& there) const {
  const float slower = v.goes_out ? 1.1f : v.stays_near ? 1.3f : 1.2f, on_way = out ? rate : 0.0f, soon = on_way * 0.4f + his;
  if (!(slower * mine >= on_way * 0.71f + his) || (close && !(soon <= rate * 1.2f))) return true;
  if (!v.alone) return false;
  if (pitch.goal_area_half_width + 1.0f > std::fabs(there.z) && soon > rate * 0.8f && std::fabs(ball(static_cast<int32_t>(his)).x) > pitch.goal.line + 0.5f) return true;
  return !(on_way * 0.71f + his <= mine * 1.1f);
}

// Before he sets out: not while the rival shoots, nor for a ball that is played to somebody else unless it comes straight at him.
bool Leaving::may_be_meant(const BoardPlayer& rival) const {
  if (rival.action == kShoots && rival.before_touch()) return false;
  const int32_t next = v.next.player;
  if (!(level_squared(he.meets_ball, b.next_place) < 0.01f) || !is_player(next) || he_is(next)) return true;
  const float frames = b.frames_of(next);
  if (frames < kKnown && pitch.goal.line <= std::fabs(ball(static_cast<int32_t>(frames)).x)) return true;
  return off(ball_way(), to_him()) <= 10.0f && !(off(ball_way(), direction(he.meets_ball, he.place)) > 10.0f);
}

// 0x1421162C0
bool Leaving::for_loose_ball(bool& weighed) {
  const auto mine = static_cast<float>(he.soon);
  const float lead = out ? mine * 0.65f : 0.0f;
  if (!out) m.rival = kNoPlayer;
  if (!(mine < kKnown && mine <= rate * 3.3f) || marked_to_dip(v.mind)) return false;
  const int32_t rival = b.others_of(v.mind.asks.player)[0].player;
  const bool changed = m.rival != rival, first = he_is(b.arrivals[own][0].player), own_side = v.mind.touch.side == static_cast<int32_t>(own), known = is_player(rival);
  m.rival = rival;
  float his = known ? static_cast<float>(player(rival).soon) : 0.0f;
  if (!own_side && ball_goes_wide(his, mine, first)) return false;
  if (high_ball(b, v.mind.asks.player)) return for_high_ball(mine, his, lead, first, changed) && (weighed = true);

  const Vec3 there = ball(static_cast<int32_t>(mine));
  const float ahead = std::fabs(there.x), aside = std::fabs(there.z);
  if (known) {
    if (!d.beaten) his = static_cast<float>(nearest_frame(b.ball, player(rival).newest_meeting));
    else if (stays_high(b, v.mind.asks.player)) his = static_cast<float>(d.beaten_from);
  }
  if (!in_time(mine, his, ahead > pitch.goal_area_x - 1.0f && pitch.goal_area_half_width > aside, there)) return false;
  if (ahead > (out ? 3.0f : 0.0f) + ((own_side ? 2.0f : 0.0f) + pitch.goal.line)) return false;
  const float wide = v.goes_out ? pitch.penalty_area_half_width : v.stays_near ? pitch.goal_area_half_width : (pitch.penalty_area_half_width + pitch.goal_area_half_width) * 0.5f;
  if (aside > wide && (!first || rate * 1.5f + mine > lead * 1.6f + his)) return false;
  if (!out && !may_be_meant(known ? player(rival) : BoardPlayer{})) return false;

  // Against the men of his own side.
  const auto& touch = v.mind.touch;
  if (!first && ((own_side && ((touch.kind >= 1 && touch.kind <= 3) || touch.kind == 16) && !he_is(touch.meant_for)) || rate + lead <= mine)) return false;
  const int32_t mate = b.arrivals[own][first ? 1 : 0].player;
  if (!is_player(mate) || b.arrivals[own][1].frames >= 10000.0f) return true;
  const float theirs = b.frames_of(mate);
  const Vec3 mate_at = theirs >= kKnown ? player(mate).newest_meeting : ball(static_cast<int32_t>(theirs));
  if (own_side && theirs < kKnown && (std::fabs(mate_at.x) > pitch.goal.line || std::fabs(mate_at.z) > pitch.half_width)) return true;
  float spare = rate * 0.5f, more = rate * (v.goes_out ? 0.8f : v.stays_near ? 1.5f : 1.2f);
  if (v.goes_out) {
    if (v.mind.asks.may_handle && ahead > pitch.penalty_area_x + 2.0f) spare += spare;
  } else if (!(pitch.penalty_area_x + 2.0f <= ahead)) {
    more += more;
  } else if (v.mind.asks.may_handle) {
    spare *= 1.5f;
  }
  if (his >= (spare + theirs) + lead && more + mine >= theirs + lead) return false;
  if (more + mine >= (out ? more : 0.0f) + theirs && (pitch.penalty_area_x + (v.stays_near ? 3.0f : v.goes_out ? -5.0f : 0.0f) > ahead || aside > pitch.goal_area_half_width)) return false;
  weighed |= (his > rate * 0.5f + mine || (his > mine && mine > theirs)) && (!saves_or_picks_up(he.action) || (he.touch != 0 && (he.played == 0 || he.touch >= he.played)));
  return true;
}

}  // namespace

void leaves_for_ball(const KeeperOutView& v, KeeperDecision& d, KeeperMemory& m) {
  if ((d.task != KeeperTask::none && d.task != KeeperTask::presses) || v.mind.asks.steered || (v.mind.asks.board.phase == 1 && v.phase_frames == 1)) return;
  bool weighed = false;
  m.comes_out = Leaving(v, d, m).goes(weighed);
  if (weighed) d.weighed = true;
  if (m.comes_out) d.task = KeeperTask::presses;
}

}  // namespace pes::match
