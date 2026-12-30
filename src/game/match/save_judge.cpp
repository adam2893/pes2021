#include "match/save_judge.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/body_height.h"
#include "match/next_play.h"
#include "match/pitch_lines.h"
#include "match/save_kick.h"
#include "math/ramp.h"

namespace pes::match {
namespace {

using math::ramp_up;
using math::turn;
using math::wrapped_degrees;

constexpr int32_t kPenaltyKick = 6;       // SaveSituation::restart
constexpr int32_t kPresses = 62, kCatches = 67, kCatchAction = 56;   // BoardPlayer::work and ::action
constexpr int32_t kLast = BallPath::kPoints - 1;
constexpr size_t kFirst = 6;               // of each side's list of who is first at the ball, so many count
constexpr float kBallWidth = 0.21737187f;
constexpr bool within(int32_t v, int32_t from, int32_t to) { return v >= from && v <= to; }
constexpr bool plays_ball(int32_t action) { return within(action, 7, 10); }   // a trap or an open kick
float far_from(const Vec3& a, const Vec3& b) { return level_squared(a, b); }

class Judge {
 public:
  Judge(const SaveSituation& situation, const SaveJudgeView& view)
      : s(situation), v(view), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), opponents(b.others_of(view.player)), pitch(b.pitch), rate(static_cast<int32_t>(situation.rate)), first(static_cast<int32_t>(situation.rate / 6.0f - 1.0f)), second(static_cast<int32_t>(situation.rate * 1.1f)), own_frames(b.frames_of(view.player)), last(view.last) {
    static_cast<SaveOrder&>(s) = {}, s.begins = s.place, s.begins_facing = s.facing;
  }
  SavePlan look();
  LaterCatch look_later(const SaveFrom& from, int32_t waits, int32_t until);
  SaveChance parry_later(const SaveFrom& from, int32_t waits, int32_t until);
  SaveChance punch_later(const SaveFrom& from, int32_t waits, int32_t until);
  SaveChance look_for_tackle();
  bool others_first() const;

 private:
  const Vec3& ball(int32_t n) const { return s.ball.point(n).position; }
  float ball_step(int32_t n) const {   // metres in a frame, now in space and later over the ground; 0x140A57650
    n = std::min(n, kLast - 1);
    return n ? level({}, s.ball.step(n + 1, s.rate)) : length(s.ball.step(0, s.rate));
  }
  float kmh(float step) const { return kmh_from(step, s.rate); }
  static float length(const Vec3& a) { return std::sqrt((a.y * a.y + a.x * a.x) + a.z * a.z); }
  float own_kmh() const { return kmh(length(he.expected)); }
  float to(const Vec3& place) const { return direction(s.begins, place); }
  float off(float way) const { return std::fabs(turn(s.begins_facing, way)); }
  bool penalty_kick() const { return s.restart == kPenaltyKick; }
  float opponent_frames() const { return opponents[0].frames; }
  float height(size_t part) const { return kBodyHeights[part] * s.body; }
  float to_from_here(const Vec3& place) const { return direction(he.place, place); }
  float highest() const { return v.marks_before.one_height - 1 > std::max(0, start) && v.marks_before.only_low ? height(4) : 100.0f; }
  float lowest() const { return v.marks_before.one_height - 1 > std::max(0, start) && v.marks_before.only_high ? height(2) : -100.0f; }

  int32_t opponents_near(int32_t frames, float metres) const;
  bool goes_near_goal() const;
  std::optional<bool> may_have_it(const Arrival& who, size_t at, int32_t n) const;
  bool beaten_at(int32_t n) const;
  bool not_worth(SaveKind kind, int32_t n, int32_t sector, bool close, bool other) const;
  int32_t sector(int32_t n) const;
  bool moves_away(int32_t n, float more = 0.0f) const;

  bool in_catch();
  bool outside_area() const { return pitch.penalty_area_x > std::fabs(s.begins.x) || std::fabs(s.begins.z) > pitch.penalty_area_half_width; }
  bool somebody_between() const;
  void begins_from(const SaveFrom& from, int32_t waits) { start = s.now = waits, s.begins = from.place, s.begins_facing = from.facing; }
  void rules_out();
  void rules_out_parry();
  void rules_out_punch();
  bool waits_for_slow_ball();
  bool others_in_the_way(int32_t n);
  bool ask(SaveKind kind, int32_t n, bool close = false, bool other = false);
  bool late_for_ball(int32_t n) const;
  bool catch_at(int32_t n, bool no_close, bool no_plain, bool no_other);
  void tries_catch(int32_t n, int32_t sector);
  bool parry_makes_sense(int32_t n);
  bool parry_at(int32_t n, bool no_scoop, bool no_parry);
  void tries_parry(int32_t n, int32_t sector);
  bool punch_at(int32_t n);
  void tries_punch(int32_t n, int32_t sector);

  SaveSituation s;                          // its `begins`: where he will be when he begins, `start` frames from now
  const SaveJudgeView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const std::array<Arrival, 11>& opponents;
  const PitchMeasures& pitch;
  const int32_t rate, first, second;        // frames: a second, the first that he looks at, and where his look ends at the latest
  const float own_frames;                   // until he can have the ball himself
  int32_t last, start = 0;
  SavePlan plan;
  SaveTrial trial;
  bool catch_closed = false, parry_closed = false, punch_closed = false;   // no more tries
  bool catch_waits = true, parry_waits = true, punch_waits = true;         // there is none that has to begin now
  bool close = false, hurried = false;       // he goes to meet a slow ball; since an opponent comes
  bool caught_next = false, parried_next = false, punched_next = false;    // the last try has a frame to spare: the next point is tried in any case
  bool scoop_fits = false;
  int32_t skip_punches = -1;
};

// 0x140A4F720
int32_t Judge::opponents_near(int32_t frames, float metres) const {
  const auto after = static_cast<float>(frames);
  return static_cast<int32_t>(std::ranges::count_if(b.opponents_of(v.player), [&](const BoardPlayer& o) {
    return square(s.begins.z - (after * o.expected.z + o.place.z)) + square(s.begins.x - (after * o.expected.x + o.place.x)) < metres * metres;
  }));
}

// 0x140508600: somebody else is between him and the ball, or plays it, before frame n.
bool Judge::goes_near_goal() const { return !(pitch.penalty_area_x - 5.0f > -v.sight.attack_side * b.next_place.x || b.next_place.z > pitch.penalty_area_half_width); }
// Whether one of the first at the ball counts at all: true when he plays it before frame n, nothing when his way still has to be looked at.
std::optional<bool> Judge::may_have_it(const Arrival& who, size_t at, int32_t n) const {
  if (who.player == v.player) return false;
  const BoardPlayer& o = b.players[static_cast<size_t>(who.player)];
  const bool sent = o.goes_for_ball();
  if (plays_ball(o.action) && !o.touched && o.touch != 0) {
    if (o.touch < o.played) return false;
    if (o.touch - o.played < n) return true;
    if (n > 0) return false;
  }
  if ((at > 2 && !sent) || (side_of(who.player) == side_of(v.player) && v.side_stays)) return false;
  if (!sent && (who.frames > static_cast<float>(std::min(n, kLast) + 4 * rate) || who.frames > s.rate * 3.5f)) return false;
  return {};
}
bool Judge::beaten_at(int32_t n) const {
  if (!goes_near_goal()) return false;
  const auto after = static_cast<float>(n);
  if (s.owner && ball(0).y < 0.5f && !(after <= opponent_frames())) return true;
  const Vec3& there = ball(n);
  if (there.y >= 3.0f) return false;
  const float way = direction(he.place, there), lane = level(he.place, there) + (ramp_up(after, 0.0f, s.rate) * 100.0f * 2.2f / 100.0f + 0.0f);
  const auto later = [&](const Vec3& place, const Vec3& step) { return Vec3{after * step.x + place.x, 0.0f, after * step.z + place.z}; };
  const Vec3 own = later(he.place, he.step);
  float goes = wrapped_degrees(s.from_ball + 180.0f);
  if (const float then = direction(own, there); std::fabs(turn(then, goes)) <= 90.0f) goes = then;
  for (const auto& list : b.arrivals) {
    for (size_t i = 0; i < kFirst; ++i) {
      if (!is_player(list[i].player)) break;
      if (const auto known = may_have_it(list[i], i, n)) {
        if (*known) return true;
        continue;
      }
      const BoardPlayer& o = b.players[static_cast<size_t>(list[i].player)];
      const Vec3 his = later(o.place, o.step);
      if (!in_lane(his, he.place, way, 1.2f, lane)) {
        if (!o.goes_for_ball() || !(far_from(o.place, his) > far_from(o.place, o.aim)) || !in_lane(o.aim, he.place, way, 1.5f, lane)) continue;
      }
      if (!(std::fabs(turn(goes, direction(his, there))) > 30.0f) && v.asked_gait >= 3 && far_from(his, there) > far_from(own, there)) continue;
      if (!o.lies && there.y <= o.reach() + kBallWidth / 2.0f) return true;
    }
  }
  return false;
}

// 0x140508600, asked for no frame: somebody else meets the ball on its way to where he can have it.
bool Judge::others_first() const {
  if (!goes_near_goal()) return false;
  if (s.owner && ball(0).y < 0.5f && !(own_frames <= opponent_frames())) return true;
  const Vec3 &now = ball(0), &there = ball(own_frames >= 250.0f ? kLast : static_cast<int32_t>(own_frames));
  const float back = direction(there, now), far = level(there, now), goes = wrapped_degrees(back + 180.0f), soon = static_cast<float>(static_cast<int32_t>(s.rate * 0.2f + 0.5f));
  const auto then = static_cast<float>(static_cast<int32_t>(own_frames));
  const auto later = [](const BoardPlayer& o, float after) { return Vec3{after * o.step.x + o.place.x, 0.0f, after * o.step.z + o.place.z}; };
  for (const auto& list : b.arrivals) {
    for (size_t i = 0; i < kFirst; ++i) {
      if (!is_player(list[i].player)) break;
      if (may_have_it(list[i], i, 0)) continue;   // never true for frame 0
      const BoardPlayer& o = b.players[static_cast<size_t>(list[i].player)];
      const float near = far_from(o.place, now);
      const bool at_ball = near < 0.8f * 0.8f && near > 0.0f && 120.0f * 0.5f > std::fabs(turn(goes, direction(now, o.place)));
      if (!at_ball && !(far > 0.5f && in_lane(later(o, soon), there, back, 2.0f, far - 0.5f))) continue;
      if (!o.lies && ball(frames_to_pass(s.ball, later(o, then))).y <= o.reach() + kBallWidth / 2.0f) return true;
    }
  }
  return false;
}

// 0x1405912D0: points of the flight that he does not look at, or only at every second or fourth of them.
bool Judge::not_worth(SaveKind kind, int32_t n, int32_t where, bool close_by, bool other) const {
  if (std::fabs(ball(n + 1).x) > pitch.goal.line || s.no_steps || penalty_kick()) return false;
  if ((own_frames > static_cast<float>(3 * rate) && n > rate / 2) || n > 2 * rate) return true;
  const Vec3& there = ball(n);
  const float aside = std::fabs(he.place.x - there.x), ahead = std::fabs(he.place.z - there.z);
  const auto beyond = [&](float metres) { return aside > metres || ahead > metres; };
  const auto tenths = [&](int32_t of_second) { return of_second * rate / 10; };
  const bool odd = (n & 1) != 0, catches = kind == SaveKind::catches, punches = kind == SaveKind::punches, parries = kind == SaveKind::deflects;
  float reach = 4.0f;
  if (catches) {
    if (n > tenths(12) || (n >= tenths(10) && odd)) return true;
    if ((other || close_by) && !(n < tenths(8) && n >= rate / 4 && (!other || there.y >= kBallWidth || n >= rate / 2))) return true;
    reach = 6.0f;
  } else if (punches) {
    if (n < rate / 4 || n > tenths(12) || (n >= tenths(8) && odd)) return true;
    reach = 5.0f;
  } else {
    if (n > tenths(8) || (n > tenths(7) && odd)) return true;
    if (parries) reach = std::fabs(he.place.x) > std::fabs(there.x) + 2.0f ? 3.5f : 5.0f;
  }
  if (close_by && (catches || parries)) {
    if (there.y > height(6) + kBallWidth || where > 2) return true;
    if (where == 2) reach = 3.0f;
  } else if (catches || parries) {
    float side = catches ? 5.0f : 10.0f;
    if (where >= 3 && other) return true;
    if (where >= 4) side = 1.0f;
    else if (where == 3) side = 3.0f;
    else if (other) side = 3.5f;
    else if (where == 1 && (n < tenths(4) || parries)) side = 4.0f;
    if (beyond(side)) return true;
  } else if (punches && beyond(where >= 4 ? 0.5f : where == 3 ? 2.0f : 10.0f)) {
    return true;
  }
  if (beyond(reach) || (catches && there.y > 4.0f) || there.y > 4.5f) return true;

  const float fast = kmh(ball_step(n));
  if (rate / 4 < n && n < rate / 2) return false;
  if (fast >= 30.0f) {
    if (fast >= 60.0f) return false;
    if ((there.y > 3.5f || n < tenths(3) || n > rate) && beyond(3.0f) && odd) return true;
    if (fast >= 45.0f) return false;
    if ((!catches && kind != SaveKind::snaps_under && kind != SaveKind::blocks) || other) return (v.reaction != 0 || n > rate / 2) && odd;
    return catches && n > rate / 2 && odd;
  }
  if (odd && ((!catches && !punches) || (own_kmh() <= 16.0f && (there.y < 2.0f || close_by || other)) || where == 1)) return true;
  return !catches && n > 3 * rate / 4 && n % 4 != 0;
}

// Where the ball is then, seen from where he faces: 1 ahead, 2 aside, 3 and 4 behind.
int32_t Judge::sector(int32_t n) const {
  const float by = angle(direction(he.place, ball(n)), s.facing);
  return by < 45.0f ? 1 : by < 110.0f ? 2 : by >= 135.0f ? 4 : 3;
}

// He runs, and with the step of now the ball is farther from him a frame later than in frame n.
bool Judge::moves_away(int32_t n, float more) const {
  const auto distance = [&](int32_t frame) {
    const auto after = static_cast<float>(frame);
    return square(after * he.step.z + he.place.z - ball(frame).z) + square(after * he.step.x + he.place.x - ball(frame).x);
  };
  return distance(n + 1) >= distance(n) + more;
}

// He is about to catch it: where the ball still passes. 0x140582CB0
bool Judge::in_catch() {
  if ((he.work != kCatches && he.action != kCatchAction) || !he.before_touch()) return false;
  for (int32_t n = 0; n < second; ++n) {
    if (far_from(v.met_last, ball(n)) < 0.01f) return plan.catching.frame = n, true;
  }
  return false;
}

// 0x140584EA0
void Judge::rules_out_parry() {
  if (v.steered && s.owner) {
    plan.parrying.frame = rate / 3, plan.parrying.settled = parry_closed = true;
  } else if (6500.0f / (s.rate * 3600.0f) > ball_step(start) && (!s.saving || opponent_frames() <= s.rate * 1.25f)) {
    parry_closed = true;
  }
}
// 0x140587920
void Judge::rules_out_punch() {
  if (stays_high(b, v.player) ? opponents_near(rate / 4, 7.0f) == 0 : opponents_near(0, 9.0f) == 0) punch_closed = true;
}

void Judge::rules_out() {
  if (v.thorough && !v.own_touch_last && opponent_frames() > static_cast<float>(v.last) + s.rate * 0.6f && he.work != kPresses) parry_closed = punch_closed = true;

  if (in_catch()) catch_closed = plan.catching.settled = true;
  else if (outside_area()) catch_closed = true;
  else close = waits_for_slow_ball();
  rules_out_parry(), rules_out_punch();
}

bool Judge::waits_for_slow_ball() {
  const float flight = angle(s.facing, math::direction_degrees(s.ball.velocity));
  if (!(length(s.ball.velocity) * 3.6f < 40.0f) && !(flight > 90.0f)) return false;
  if (v.asked_gait <= 1 && !(own_kmh() > 5.0f)) return false;
  if (s.rate * 1.4f > opponent_frames()) return hurried = true;
  const float by = off(to(ball(0)));
  if (by > (v.lets_come ? 40.0f : 18.0f) || flight < 20.0f) return true;
  return (v.lets_come ? 104.0f : 110.0f) > flight && flight > 60.0f;
}

// True: nothing is left to look for.
bool Judge::others_in_the_way(int32_t n) {
  if (!plan.beaten) plan.beaten_from = n;
  catch_closed = plan.beaten = true;
  if (!catch_waits && plan.catching.frame >= 0) plan.catching.settled = true, plan.beaten = false;
  bool over = true;
  if (parry_waits) {
    if (n < 5 * rate / 8 && n - plan.beaten_from < rate / 10 && ball(n).y > height(2)) over = false, plan.parrying.under_threat = true;
  } else if (plan.parrying.frame >= 0) {
    plan.parrying.settled = true, plan.beaten = false;
  }
  parry_closed = over, punch_closed = true;
  if (!punch_waits && plan.punching.frame >= 0) plan.punching.settled = true, plan.beaten = false;
  return over;
}

bool Judge::ask(SaveKind kind, int32_t n, bool close_by, bool other) {
  s.kind = kind, s.meets = ball(n), s.until = n - 1, s.close = close_by, s.other_close = other;
  const bool before = trial.awkward;
  trial = try_save(s, v.trial);
  trial.awkward |= before;   // the original never takes this mark back while he looks
  return trial.can;
}

// 0x140581D40: a point that he does not reach in time, although he will be in reach of the ball. Whether it makes no sense to wait for a better one.
bool Judge::late_for_ball(int32_t n) const {
  if (off(to(ball(n))) <= 90.0f && off(direction(ball(start), ball(n))) > 75.0f) return true;
  return per_frame(16.0f, s.rate) >= ball_step(start) || penalty_kick();
}

// 0x140581D40. True: he has it there.
bool Judge::catch_at(int32_t n, bool no_close, bool no_plain, bool no_other) {
  SavePlan::Catch& c = plan.catching;
  const auto after = static_cast<float>(n);
  const int32_t until = n - start;
  const Vec3& there = ball(n);
  const auto has_time = [&](bool closes) {
    c.frame = trial.spare, c.meets = until, catch_waits = true;
    if (closes && until > rate / 2) catch_closed = true;
    return false;
  };
  const auto in_reach = [&] { return trial.why_not == 1 || trial.why_not == 4 || trial.why_not == kLeavesArea; };
  const auto leaves_at_line = [&] {   // the ball is about to leave his area at the goal
    return trial.why_not == kLeavesArea && std::fabs(ball(start).x) > pitch.goal.line - 3.0f && pitch.goal.half_width + 1.0f > std::fabs(ball(start).z) && until < rate / 2;
  };
  const auto at_once = [&](bool& how) {
    if (trial.spare < 0 || v.reaction > 0) return false;
    c.frame = until, c.wanted = trial.wanted;
    if (trial.spare > 0) return !(catch_waits = true);
    how = true, catch_waits = false, catch_closed = true;
    return true;
  };
  // What a refused try means: nothing (the next kind of try), or the answer.
  const auto refused = [&](bool& how) -> std::optional<bool> {
    if (trial.why_not == 0) {
      if (trial.spare == 0) return at_once(how);
      if (trial.spare > 0) return has_time(true);
      return {};
    }
    if (trial.spare <= 0 || !in_reach()) return {};
    if (leaves_at_line()) return !(catch_closed = true);
    if (late_for_ball(n)) return has_time(true);
    return {};
  };

  const bool he_is_nearer = opponent_frames() > s.rate * 0.5f + after || (s.opponent_from_ball > s.far_from_ball && opponent_frames() > after);
  if (kmh(ball_step(n)) < 75.0f && he_is_nearer && !no_other) {
    if (ask(SaveKind::catches, n, false, true)) return at_once(c.other_close);
    if (const auto answer = refused(c.other_close)) return *answer;
  }
  if (close && !no_close) {
    if (ask(SaveKind::catches, n, true)) return at_once(c.close);
    if (const auto answer = refused(c.close)) return *answer;
  }
  if (no_plain) return false;
  const bool can = ask(SaveKind::catches, n);
  if (!can && trial.spare < 0) return false;
  if (v.marks_before.holds_line && !within(trial.clip, 1363, 1365)) return false;
  if (!can) {
    const bool time = trial.spare + start > v.reaction;
    if (time && trial.why_not == 0) return has_time(true);
    if (time && catch_waits && in_reach()) {
      if (leaves_at_line()) return !(catch_closed = true);
      if (late_for_ball(n)) return has_time(false);
    }
    if (trial.why_not == 3) {
      if (n > rate && moves_away(n) && far_from(plus(he.place, after, he.step), there) > 16.0f) catch_closed = true;
      return false;
    }
    if (trial.why_not != 0) {
      const bool out_of_reach = trial.why_not == 2 || trial.why_not == 4 || trial.why_not == 10;
      if (out_of_reach && n > rate && trial.spare > rate / 4 && kmh(ball_step(n)) > own_kmh() && moves_away(n)) catch_closed = true;
      return false;
    }
  }
  if (trial.spare < 0 || v.reaction > 0) return false;
  c.frame = until, c.wanted = trial.wanted;
  if (trial.spare > 1) return !(catch_waits = true);
  catch_waits = false, c.close = false, c.meets = until;
  const SaveClass& w = trial.wanted;
  const bool high_ahead = there.y > 1.0f && off(to(there)) < 15.0f && far_from(s.begins, there) < 1.21f;
  // Easy enough to wait whether a later point is better.
  if (!close && !hurried && !high_ahead && w != SaveClass{0, 0, 1} && w.depth != 2 && !trial.awkward) return true;
  return catch_closed = true;
}

void Judge::tries_catch(int32_t n, int32_t where) {
  const bool no_close = !close || not_worth(SaveKind::catches, n, where, true, false), no_plain = not_worth(SaveKind::catches, n, where, false, false),
             no_other = not_worth(SaveKind::catches, n, where, false, true);
  const bool again = caught_next;
  caught_next = false;
  if (!again && no_close && no_plain && !no_other) return;   // the original skips the third kind of try, too
  const bool has = again ? catch_at(n, false, false, false) : catch_at(n, no_close, no_plain, no_other);
  if (catch_closed) plan.catching.settled = has;
  if (has && trial.spare == 1 && trial.why_not == 0) caught_next = true;
}

// 0x140583EB0: whether a parry there would help, apart from whether he gets there.
bool Judge::parry_makes_sense(int32_t n) {
  const Vec3& there = ball(n);
  const float fast = kmh(ball_step(n)), way = to(there), across = off(way), own_line = -v.sight.attack_side * pitch.goal.line;
  if (plan.parrying.frame > -1) {
    if (across > 90.0f) return parry_closed = true;
    const float post = s.begins.z > there.z ? -pitch.goal.half_width : pitch.goal.half_width;
    if (std::fabs(turn(way, to({own_line, 0.0f, post}))) < 6.0f) return parry_closed = true;
  }
  const float top = pitch.goal.bar_thickness + pitch.goal.height;
  if (s.ball.step(n, s.rate).y < 0.0f && std::fabs(std::fabs(there.x) - pitch.goal.line) < 0.1f && there.y > top && top + 0.1f > there.y && pitch.goal.half_width > std::fabs(there.z))
    return false;   // it comes down on the bar
  const float to_ball = wrapped_degrees(s.from_ball + 180.0f), turned_away = off(to_ball);
  scoop_fits = true;
  if (turned_away > 65.0f && std::fabs(turn(to_ball, way)) > 125.0f) {   // it flies over him
    int32_t down = 0;
    while (down < kLast && !(s.body * 1.8f > ball(down).y)) ++down;
    if (far_from(s.begins, ball(down)) < 1.1024998f) return false;
  }
  if (across > 130.0f && (across <= 170.0f || turned_away >= 10.0f)) return false;
  if (fast >= 33.0f) return true;
  if (std::fabs(turn(math::direction_degrees(s.ball.step(0, s.rate)), v.sight.attack_side == 1.0f ? 90.0f : 270.0f)) >= 90.0f) {   // to his goal
    if (fast >= 15.0f || opponent_frames() <= s.rate * 0.35f + own_frames) return true;
  }
  return s.saving ? opponent_frames() < s.rate * 1.25f : opponent_frames() < s.rate;
}

// 0x140584480
bool Judge::parry_at(int32_t n, bool no_scoop, bool no_parry) {
  SavePlan::Parry& p = plan.parrying;
  const Vec3& there = ball(n);
  const float fast = kmh(ball_step(n)), way = to(there);
  if (!no_scoop && scoop_fits && ask(SaveKind::scoops_out, n)) {
    const Vec3 step = s.ball.step(0, s.rate);
    const bool from_behind = off(math::direction_degrees(step)) > 150.0f;
    const float home = angle(to_from_here(v.looks_at), wrapped_degrees(s.from_own_goal + 180.0f));
    const SaveClass& w = trial.wanted;
    const bool fits = w.reach > 0 || ((w.depth < 2 || !from_behind || (fast <= 55.0f && home <= 120.0f)) &&
                                      (w.depth != 0 || !within(w.height, 2, 4) || !from_behind || home <= 120.0f || step.y >= 0.025f));
    if (fits && v.reaction <= 0 && (p.frame <= 0 || p.scoops)) {
      p.frame = n - start, p.scoops = parry_closed = true, parry_waits = false;
      return true;
    }
  }
  const float now = turn(s.begins_facing, to(ball(0)));
  if (std::fabs(now) > 80.0f && std::fabs(now) < 100.0f && (now >= 0.0f) == (turn(s.begins_facing, way) >= 0.0f)) return false;
  if (no_parry) return false;
  if (!ask(SaveKind::deflects, n)) {
    if (trial.spare < 0 || trial.spare + start <= v.reaction) return false;
    if (trial.why_not == 0) {
      if (!parry_waits || p.frame <= -1 || off(way) <= 40.0f) parry_waits = true, p.frame = trial.spare;
      parry_closed = true;
    } else if (parry_waits) {
      if (trial.why_not == 1) {
        if (n > rate) parry_closed = true;
      } else if ((trial.why_not == 2 || trial.why_not == 4) && n > rate / 2 && trial.spare > rate / 4 && fast > own_kmh() && far_from(he.place, ball(n + 1)) >= far_from(he.place, there)) {
        parry_closed = true;
      }
    }
    return false;
  }
  if (trial.spare < 0 || v.reaction > 0) return false;
  const int32_t before = p.frame;
  const bool waited = parry_waits;
  p.frame = n - start, parry_waits = trial.spare > 1 || trial.steps_first;
  if (parry_waits) return false;
  if (trial.awkward) return parry_closed = true;
  // Between him and the post on that side: from where he can still wait until the ball is nearer.
  const float across = off(way), out = v.sight.attack_side == -1.0f ? 270.0f : 90.0f, own_line = -v.sight.attack_side * pitch.goal.line, posts = pitch.goal.half_width;
  float post = there.z - s.begins.z >= 0.0f ? posts : -posts;
  if (off(out) <= 90.0f) post = turn(s.begins_facing, way) >= 0.0f ? -(v.sight.attack_side * posts) : v.sight.attack_side * posts;
  const float to_post = turn(out, to({own_line, 0.0f, post})), next = turn(out, to(ball(n < kLast ? n + 1 : n)));
  if (next * to_post > 0.0f) {
    if (fast > 80.0f && std::fabs(to_post) > std::fabs(next) + 30.0f && across < 60.0f) return false;
    if (before >= 0 && std::fabs(next) > std::fabs(to_post)) {
      p.frame = before, parry_waits = waited;
      return false;
    }
  }
  if (std::fabs(turn(out, way)) < 45.0f && angle(out, s.facing) < 60.0f && !plan.beaten) return false;
  if (across < 45.0f && level(s.begins, there) > 1.0f) return false;
  return parry_closed = true;
}

void Judge::tries_parry(int32_t n, int32_t where) {
  const bool no_scoop = !scoop_fits || not_worth(SaveKind::scoops_out, n, where, false, false), no_parry = not_worth(SaveKind::deflects, n, where, false, false);
  const bool again = parried_next;
  parried_next = false;
  if (!again && no_scoop && no_parry) return;
  const bool has = again ? parry_at(n, false, false) : parry_at(n, no_scoop, no_parry);
  if (parry_closed) plan.parrying.settled = has;
  if (has && trial.spare == 1 && trial.why_not == 0) parried_next = true;
}

// 0x140587100
bool Judge::punch_at(int32_t n) {
  SavePlan::Way& p = plan.punching;
  const Vec3& there = ball(n);
  const float own_line = -v.sight.attack_side * pitch.goal.line, posts = pitch.goal.half_width, way = to_from_here(there);
  const float left = to_from_here({own_line, 0.0f, posts}), right = to_from_here({own_line, 0.0f, -posts});
  if (he.place.x >= 0.0f ? way > left && right > way : way > right && left > way) return false;   // behind him, in the goal
  if (length(s.ball.velocity) * 3.6f > 90.0f) return false;
  if (ask(SaveKind::punches, n)) {
    if (trial.spare < 0 || v.reaction > 0) return false;
    punch_waits = false;
    if (!within(p.frame, 0, kLast) || std::fabs(ball(n - start).z) > std::fabs(ball(p.frame).z)) p.frame = n - start;
    const float goes = trial.parried_to, nearest = s.nearest_opponent.value_or(-1.0f);
    if (nearest > 1.8f) {   // there is room: only out of the middle and away from the goal
      if (s.begins.z >= 0.0f ? goes > 90.0f && goes < 270.0f : goes < 90.0f || goes > 270.0f) return false;
      if (s.begins.x < 0.0f ? goes > 180.0f : goes < 180.0f) return false;
    }
    if (!(nearest <= 5.0f) && !(far_from(he.place, there) <= 1.9599999f)) return false;
    if (!(height(6) < there.y) && !(std::fabs(turn(v.nearest_way, goes)) >= 20.0f)) return false;
    p.frame = n - start;
    return punch_closed = true;
  }
  if (trial.spare < 0) return false;
  const float then = ball(n + 1).y;
  if (trial.why_not == 8 && (then > 4.0f || (std::fabs(then - there.y) < kBallWidth / 2.0f && then > 3.5f))) skip_punches = 2;
  if (trial.spare + start > v.reaction && within(trial.why_not, 0, 1)) {
    p.frame = n - start, punch_waits = punch_closed = true;
    return false;
  }
  if (!within(trial.why_not, 4, 5) && !within(trial.why_not, 10, 11)) return false;
  if (n <= rate / 2) return false;
  if (kmh(ball_step(n)) > own_kmh() && moves_away(n, 0.8f)) punch_closed = true;
  if ((trial.why_not == 5 || trial.why_not == 11) && angle(way, s.facing) > 90.0f) punch_closed = true;
  return false;
}

void Judge::tries_punch(int32_t n, int32_t where) {
  const bool again = punched_next, not_here = not_worth(SaveKind::punches, n, where, false, false);
  punched_next = false;
  if (skip_punches > 0 || (!again && not_here)) return;
  const bool has = punch_at(n);
  if (punch_closed) plan.punching.settled = has;
  if (has && trial.spare == 1 && trial.why_not == 0) punched_next = true;
}

SavePlan Judge::look() {
  rules_out();
  if (catch_closed && parry_closed && punch_closed) return plan;
  const float highest = v.marks.one_height > 0 && v.marks.only_low ? height(4) : 100.0f, lowest = v.marks.one_height > 0 && v.marks.only_high ? height(2) : -100.0f;
  const bool in_a_hurry = !v.thorough && last < rate / 2;
  if (!in_a_hurry) {
    for (int32_t n = 0; n < first; ++n) {
      if ((!plan.beaten && !beaten_at(n)) || penalty_kick()) continue;
      catch_closed = parry_closed = plan.beaten = true, plan.beaten_from = n;
      if (ball(n).y < 2.0f || punch_closed) return plan;
    }
  }
  if (last == 0) last = rate / 4 + first;
  else if (!penalty_kick()) last = std::min(last + rate / 2, kLast);
  s.low_parry = static_cast<float>(rate) > opponent_frames();

  for (int32_t n = first; n < last; ++n) {
    if (skip_punches > 0) --skip_punches;
    const Vec3& there = ball(n);
    const float x = std::fabs(there.x);
    if (x > pitch.goal.line) break;
    if (pitch.penalty_area_x > x || std::fabs(there.z) > pitch.penalty_area_half_width || there.y > highest || lowest > there.y) continue;
    const bool try_catch = !catch_closed;
    if (try_catch && plan.catching.frame > -1 && off(to(there)) > 60.0f) catch_closed = true;
    scoop_fits = false;
    const bool parry = !parry_closed && parry_makes_sense(n), punch = !punch_closed && height(2) <= there.y;
    if (!in_a_hurry && (plan.beaten || beaten_at(n)) && !penalty_kick() && others_in_the_way(n)) break;
    const int32_t where = sector(n);
    s.seen = seen_ball(v.sight, there);
    if (!catch_closed && try_catch) tries_catch(n, where);
    if (!parry_closed && parry) tries_parry(n, where);
    if (!punch_closed && punch) tries_punch(n, where);
  }
  if (!catch_waits) plan.catching.settled = true;
  if (!parry_waits) plan.parrying.settled = true;
  if (!punch_waits) plan.punching.settled = true;
  return plan;
}

LaterCatch Judge::look_later(const SaveFrom& from, int32_t waits, int32_t until) {
  LaterCatch out;
  SavePlan::Catch& c = plan.catching;
  begins_from(from, waits), s.at_pace = true;
  const auto answer = [&](bool can) { return out.can = can, out.frame = c.frame, out.meets = c.meets, out; };
  if (in_catch()) return answer(true);
  if (outside_area()) return answer(false);
  const float flight = angle(s.facing, math::direction_degrees(s.ball.velocity));
  if ((length(s.ball.velocity) * 3.6f < 25.0f || flight > 90.0f) && (from.gait > 1 || kmh(length(from.step)) > 5.0f)) {
    if (s.rate * 2.0f > opponent_frames()) close = hurried = true;
    else close = off(to(ball(start))) > 15.0f || flight < 10.0f || (flight < 150.0f && flight > 60.0f);
  }
  for (int32_t n = 0; n < first; ++n) {
    if (beaten_at(n) && !penalty_kick()) return out.beaten = true, answer(false);
  }
  for (int32_t n = start + first; n < start + until && n <= kLast; ++n) {
    const Vec3& there = ball(n);
    const float x = std::fabs(there.x);
    if (x > pitch.goal.line) break;
    if (pitch.penalty_area_x + 0.5f > x || std::fabs(there.z) > pitch.penalty_area_half_width || there.y > highest() || lowest() > there.y) continue;
    if (c.frame > -1 && off(to(there)) > 60.0f) break;
    if (he.work != kPresses && beaten_at(n) && !penalty_kick()) {
      if (!catch_waits && c.frame >= 0) return answer(true);
      return out.beaten = true, answer(false);
    }
    const int32_t where = sector(n);
    s.seen = seen_ball(v.sight, there);
    const bool no_close = !close || not_worth(SaveKind::catches, n, where, true, false), no_plain = not_worth(SaveKind::catches, n, where, false, false),
               no_other = not_worth(SaveKind::catches, n, where, false, true);
    const bool has = catch_at(n, no_close, no_plain, no_other);
    if (catch_closed) return answer(has && !catch_waits);
  }
  return answer(!catch_waits);
}

SaveChance Judge::parry_later(const SaveFrom& from, int32_t waits, int32_t until) {
  const SavePlan::Parry& p = plan.parrying;
  begins_from(from, waits), rules_out_parry();
  if (parry_closed) return {p.settled, p.frame};
  for (int32_t n = start + first; n < start + until && n <= kLast; ++n) {
    const Vec3& there = ball(n);
    const float x = std::fabs(there.x);
    if (pitch.penalty_area_x + 3.0f > x || std::fabs(there.z) > pitch.penalty_area_half_width - 3.0f) continue;
    if (x > pitch.goal.line) break;
    scoop_fits = false;
    if (there.y > highest() || lowest() > there.y || !parry_makes_sense(n)) continue;
    if (!plan.beaten && beaten_at(n)) {
      plan.beaten = true;
      if (!penalty_kick()) {
        if (!parry_waits && p.frame >= 0) return {true, p.frame};
        if (parry_waits && (n >= 5 * rate / 8 || there.y <= height(2))) return {false, p.frame};
      }
    }
    s.seen = seen_ball(v.sight, there);
    const bool no_scoop = !scoop_fits || not_worth(SaveKind::scoops_out, n, 0, false, false), no_parry = not_worth(SaveKind::deflects, n, 0, false, false);
    const bool has = !(no_scoop && no_parry) && parry_at(n, no_scoop, no_parry);
    if (parry_closed) return {has && !parry_waits, p.frame};
  }
  return {!parry_waits, p.frame};
}

SaveChance Judge::punch_later(const SaveFrom& from, int32_t waits, int32_t until) {
  begins_from(from, waits), rules_out_punch();
  if (punch_closed) return {};
  for (int32_t n = start + first; n < start + until && n <= kLast; ++n) {
    const Vec3& there = ball(n);
    if (pitch.penalty_area_x + 0.5f > std::fabs(there.x) || std::fabs(there.z) > pitch.penalty_area_half_width || height(2) > there.y || not_worth(SaveKind::punches, n, 0, false, false)) continue;
    s.seen = seen_ball(v.sight, there);
    const bool has = punch_at(n);
    if (punch_closed) return {has, plan.punching.frame};
  }
  return {false, plan.punching.frame};
}

// Somebody stands where the ball comes to him, and gets up to it. 0x140A4FF30
bool Judge::somebody_between() const {
  const Vec3 own = he.place + he.step;
  const float far = level(own, ball(1)), way = direction(own, ball(1));
  if (!(far > 0.2f)) return false;
  for (int32_t player = 0; player < 22; ++player) {
    const BoardPlayer& o = b.players[static_cast<size_t>(player)];
    if (player == v.player || far_from(he.place, o.place) > far * far + 4.0f || !in_lane(o.place + o.step, own, way, 1.0f, far - 0.2f)) continue;
    if (ball(frames_to_pass(s.ball, o.place)).y <= o.reach() + 0.1f) return true;
  }
  return false;
}

SaveChance Judge::look_for_tackle() {
  constexpr int32_t kRuns = 4, kThirdKick = 10, kAction18 = 18;
  SaveChance out;
  const float to_ball = wrapped_degrees(s.from_ball + 180.0f), flight = math::direction_degrees(s.ball.velocity);
  if (off(to_ball) > 90.0f) return out;
  const int32_t plays = is_player(b.owner) ? b.owner : b.next;
  const BoardPlayer& who = is_player(plays) ? b.players[static_cast<size_t>(plays)] : *std::ranges::min_element(b.opponents_of(v.player), {}, [&](const BoardPlayer& o) { return far_from(o.place, ball(0)); });
  if (who.action == kThirdKick) return out;
  if (somebody_between() || kmh(ball_step(0)) > 70.0f) return out;
  int32_t others = static_cast<int32_t>(opponents[0].frames);
  if (const auto [player, frames] = b.arrivals[static_cast<size_t>(side_of(v.player))][0]; is_player(player) && player != v.player && plays_ball(b.players[static_cast<size_t>(player)].action)) {
    if (static_cast<int32_t>(frames) + rate / 4 < others) return out;
  }
  if (is_player(opponents[0].player)) {
    const BoardPlayer& o = b.players[static_cast<size_t>(opponents[0].player)];
    if (o.before_touch()) others = o.rest();
    if (o.action == kAction18) {
      if (o.row == 26 || o.row == 91 || o.row == 92 || o.row == 127 || o.row == 128) return out;
    } else if (o.action == kRuns && o.touch == 0 && ball_step(0) > 0.01f) {
      others = rate / 8;
    }
  }
  if (others > rate && off(to_ball) < 15.0f && off(flight) > 10.0f) return out;
  if (length(s.ball.velocity) * 3.6f >= 30.0f && angle(s.facing, flight) <= 112.5f) return out;
  const float goes = math::direction_degrees(he.expected);
  const int32_t late = -static_cast<int32_t>(s.rate * 0.11f + 0.5f);
  for (int32_t n = first; n < second; ++n) {
    const Vec3& there = ball(n);
    if (pitch.penalty_area_x + 0.5f > std::fabs(there.x) || std::fabs(there.z) > pitch.penalty_area_half_width) continue;
    if (others <= n) return out;
    if (not_worth(SaveKind::catches, n, sector(n), true, false) || (own_kmh() > 10.0f && std::fabs(turn(goes, to(there))) > 45.0f)) continue;
    s.seen = seen_ball(v.sight, there);
    if (ask(SaveKind::catches, n, true)) return {true, n};
    if (trial.spare > 0 && trial.why_not <= 1) out.frame = n;
    if ((trial.why_not == 1 || trial.why_not == 4 || trial.why_not == 10) && trial.spare < late) n += late - trial.spare;
  }
  return out;
}

}  // namespace

SavePlan judge_saves(const SaveSituation& s, const SaveJudgeView& view) { return Judge(s, view).look(); }
SaveFrom goes_on(const SaveSituation& s, const SaveJudgeView& view, int32_t waits) {
  const BoardPlayer& he = view.board.players.at(static_cast<size_t>(view.player));
  return {plus(he.place, static_cast<float>(waits), he.step), he.expected, s.facing, view.asked_gait};
}
LaterCatch judge_later_catch(const SaveSituation& s, const SaveJudgeView& view, const SaveFrom& from, int32_t waits, int32_t last) { return Judge(s, view).look_later(from, waits, last); }
SaveChance judge_later_parry(const SaveSituation& s, const SaveJudgeView& view, const SaveFrom& from, int32_t waits, int32_t last) { return Judge(s, view).parry_later(from, waits, last); }
SaveChance judge_later_punch(const SaveSituation& s, const SaveJudgeView& view, const SaveFrom& from, int32_t waits, int32_t last) { return Judge(s, view).punch_later(from, waits, last); }
SaveChance judge_tackle(const SaveSituation& s, const SaveJudgeView& view) { return Judge(s, view).look_for_tackle(); }
bool others_first(const SaveSituation& s, const SaveJudgeView& view) { return Judge(s, view).others_first(); }
bool stays_high(const MatchBoard& board, int32_t player) {
  const float over = static_cast<float>(board.players.at(static_cast<size_t>(player)).height_cm) * 0.01f / 1.8f * kBodyHeights[11] + 0.1f;
  const auto second = static_cast<int32_t>(board.rate), last = static_cast<int32_t>(board.rate * 1.1f);
  for (int32_t n = 0; board.ball.point(n).position.y <= over;) {
    if ((n += second / 6) > last) return false;
  }
  return true;
}

SeenBall seen_ball(const KeeperSight& he, const Vec3& ball) {
  const PitchMeasures& pitch = he.pitch;
  SeenBall seen{.place = math::turned(ball - he.place, -he.facing), .part = 0};
  while (seen.part < static_cast<int32_t>(kBodyHeights.size()) && !(kBodyHeights[static_cast<size_t>(seen.part)] * he.body + kBallRadius > ball.y)) ++seen.part;
  const bool past_post = std::fabs(ball.z) > pitch.goal.half_width;
  if (!he.may_save || (he.behind_line == 1 && past_post) || (he.behind_line == 2 && pitch.goal.half_width > std::fabs(ball.z))) seen.why_not = 9;
  else if (seen.place.z > he.body * 5.0f) seen.why_not = 1;
  else if (he.body * -2.0f > seen.place.z) seen.why_not = 2;
  else if (seen.place.y > kBodyHeights[11] * he.body + 0.43474373f) seen.why_not = 8;
  // Whether he would carry it over a line of his penalty area.
  Vec3 on = ball;
  go(on, direction(he.place, ball), 1.0f);
  const float side = he.place.x >= 0.0f ? 1.0f : -1.0f, x = side * pitch.penalty_area_x, line = side * pitch.goal.line, z = pitch.penalty_area_half_width;
  const std::array<Vec3, 4> corners{Vec3{x, 0.0f, z}, Vec3{x, 0.0f, -z}, Vec3{line, 0.0f, -z}, Vec3{line, 0.0f, z}};
  for (size_t i = 0; i < corners.size(); ++i) seen.marked |= cross(ball, on, corners[i], corners[(i + 1) % corners.size()]);
  return seen;
}

}  // namespace pes::match
