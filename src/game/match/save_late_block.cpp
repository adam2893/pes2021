#include "match/save_late_block.h"

#include <algorithm>
#include <cmath>
#include <optional>

#include "match/action_groups.h"
#include "match/body_height.h"
#include "match/save_trial.h"
#include "math/ramp.h"

namespace pes::match {

namespace {

constexpr float kHalfRadius = kBallRadius * 0.5f, kTwoRadii = kBallRadius * 2.0f, kThreeRadii = kBallRadius * 3.0f, kFourRadii = kBallRadius * 4.0f;
constexpr int32_t kFreeKick = 5, kShot = 5;   // SaveSituation::restart and touch_kind

float with_sign_of(float size, float v) { return v >= 0.0f ? size : -size; }

// The point of the way from a to b, seen from above, that is nearest to c. Nothing when c is not beside it. 0x140A90FD0
std::optional<Vec3> beside(const Vec3& a, const Vec3& b, const Vec3& c) {
  const float x = b.x - a.x, z = b.z - a.z, squared = z * z + x * x;
  if (squared < 0.00000011920929f) return {};
  const float share = ((x * c.x + z * c.z) - (x * a.x + z * a.z)) / squared;
  if (share < 0.0f || share > 1.0f) return {};
  return Vec3{x * share + a.x, std::max(0.0f, (b.y - a.y) * share + a.y), z * share + a.z};
}

// How sure he is of such a save, 0.3 to 1.
float sureness(int32_t ability) {
  if (ability >= 40 && ability <= 80) ability = (ability - 40) / 2 + 60;
  if (ability > 80) ability = (ability - 80) / 3 + 80;
  return std::max(math::ramp_up(static_cast<float>(ability), 20.0f, 99.0f), 0.3f);
}

class LateBlockSearch {
 public:
  LateBlockSearch(const SaveSituation& situation, const SaveJudgeView& view, bool may_handle)
      : s(situation), v(view), b(view.board), he(b.players.at(static_cast<size_t>(view.player))), goal(b.pitch.goal), rate(static_cast<int32_t>(s.rate)), may_handle_(may_handle),
        out_(v.sight.attack_side == 1.0f ? 90.0f : 270.0f), of_(situation) {
    static_cast<SaveOrder&>(of_) = {.kind = SaveKind::deflects, .late_block = true, .plain = !may_handle};
    of_.begins = he.place, of_.begins_facing = s.facing, of_.step = he.step;
  }

  SaveWays::Late answer();

 private:
  enum class Next { goes_on, stops, never };   // after a point of the flight: looks at the next one, has seen enough, or he cannot at all

  struct Point {                   // of the flight, at which he might meet the ball
    int32_t frame = 0;
    bool over_line = false;        // it crosses the goal line in the next frame
    bool runs_past = false;        // it goes by where he will be then: he has to be quick
    bool on_way = false;           // he stands beside its way to there
    float far = 0;                 // from him to where he throws himself, metres
    float way = 0;                 // and its direction
    bool reaches_out = false;      // he throws himself as far as he can towards it
  };
  struct Kept {                    // the best one so far
    bool any = false;
    int32_t frame = 0, spare = 0, reach = 0, depth = 0, why_not = 0;
    Vec3 meets;
    bool close = false, other_close = false;
    float off = 0;                 // from the ball to his hands, metres
  };

  const Vec3& ball(int32_t n) const { return s.ball.point(n).position; }
  float height_of(size_t part) const { return kBodyHeights[part] * (static_cast<float>(he.height_cm) * 0.01f * 100.0f / 180.0f); }
  int32_t in(float seconds) const { return static_cast<int32_t>(s.rate * seconds + 0.5f); }   // match frames

  bool may_begin() const;
  bool follows_flight();           // false: never
  void looks_at_himself();
  std::optional<Point> point(int32_t n);
  void aims(Point& p);
  float time_for(const Point& p) const;
  Next tries(const Point& p);
  void could_now(const Point& p, const SaveTrial& t);
  Next could_not(const Point& p, const SaveTrial& t);
  bool waits_for_reaction(const SaveTrial& t);
  bool is_possible(const Point& p, const SaveTrial& t, float off) const;
  bool is_better(const Point& p, const SaveTrial& t, float off) const;
  bool others_ahead(const SaveTrial& t) const;
  void keep(const Point& p, const SaveTrial& t, int32_t why_not, float off);
  SaveTrial ask(int32_t until);

  const SaveSituation& s;
  const SaveJudgeView& v;
  const MatchBoard& b;
  const BoardPlayer& he;
  const GoalFrame& goal;
  const int32_t rate;
  const bool may_handle_;
  const float out_;                // direction towards the other goal
  SaveSituation of_;               // what he asks for; its two marks of a close ball stay once they are set

  // Of the flight.
  int32_t crosses_ = 0;            // the frame in which the ball is over a goal line; 0: it does not come there, or is there
  bool on_goal_ = false, near_goal_ = false;
  float to_goal_ = 0;              // direction from the ball to the middle of the goal he stands before
  float goal_width_ = 0;           // of his goal seen from the ball, degrees
  float kmh_ = 0, from_ball_ = 0;
  // Of him.
  float to_own_goal_ = 0, own_kmh_ = 0;
  bool turned_ = false;            // he runs towards his own goal and faces it
  bool runs_out_ = false;          // he runs forward, fast
  // Of the search.
  int32_t first_ = -1;             // the first frame in which the ball goes past him or he stands beside its way
  bool skips_ = false;             // the next frame is not looked at
  bool both_close_ = false;
  bool gives_up_ = false;          // he need not throw himself, or it is of no use
  Kept kept_;
};

bool LateBlockSearch::may_begin() const {
  if (s.own_touch || ball(0).y > 5.0f || (s.head_at.y < 0.7f && s.far_from_ball < 2.0f) || !v.sight.may_save) return false;   // he lies, and the ball is at him
  if (b.pitch.penalty_area_x + 1.0f > std::fabs(he.place.x) || std::fabs(he.place.z) > b.pitch.penalty_area_half_width - 1.0f) return false;
  return !(angle(180.0f - with_sign_of(1.0f, he.place.x) * 90.0f, math::direction_degrees(s.ball.step(0, s.rate))) > 120.0f);
}

bool LateBlockSearch::follows_flight() {
  int32_t n = 0;
  while (n < BallPath::kPoints - 1 && !(std::fabs(ball(n).x) > goal.line)) ++n;
  if (n < BallPath::kPoints - 1) {
    crosses_ = n;
    if (const Vec3& there = ball(n); goal.height + 1.5f >= std::fabs(there.y)) {
      near_goal_ = goal.half_width + 3.0f >= std::fabs(there.z) || goal.half_width + 3.0f >= std::fabs(ball(n + 1).z);
      if (goal.half_width + 1.5f >= std::fabs(there.z)) {
        if (n == 0 && std::fabs(there.x) > goal.line + 1.0f) return false;
        on_goal_ = true;
      }
    }
  }
  const Vec3& now = ball(0);
  to_goal_ = direction(now, {with_sign_of(goal.line, he.place.x), 0.0f, 0.0f});
  if (to_goal_ > 20.0f && angle(to_goal_, math::direction_degrees(s.ball.step(0, s.rate))) < 15.0f && goal.height + 0.5f > now.y) near_goal_ = true;
  if (crosses_ > rate && angle(to_own_goal_, s.facing) < 90.0f) return false;
  goal_width_ = angle(direction(now, {s.own_goal, 0.0f, goal.half_width}), direction(now, {s.own_goal, 0.0f, -goal.half_width}));
  const Vec3& speed = s.ball.velocity;
  kmh_ = std::sqrt((speed.y * speed.y + speed.x * speed.x) + speed.z * speed.z) * 3.6f;
  from_ball_ = direction(now, he.place);
  return true;
}

void LateBlockSearch::looks_at_himself() {
  turned_ = angle(to_own_goal_, math::direction_degrees(he.expected)) < 55.0f && angle(to_own_goal_, s.facing) < 55.0f && angle(out_, s.facing) > 100.0f &&
            !(std::fabs(static_cast<float>(s.animation.info.turns.at(he.clip).angle)) > 60.0f);
  if (own_kmh_ > 13.5f && on_goal_) runs_out_ = kmh_from(math::turned(he.step, math::wrapped_degrees(s.facing * -1.0f)).z, s.rate) > 11.0f;
}

// Whether he looks at this point at all, and how the ball and he come there.
std::optional<LateBlockSearch::Point> LateBlockSearch::point(int32_t n) {
  const Vec3 &there = ball(n), &next = ball(n + 1), &now = ball(0);
  const float x = std::fabs(there.x), z = std::fabs(there.z), line = goal.line + kHalfRadius;
  Point p{.frame = n, .over_line = std::fabs(next.x) > line && line > x};
  if (b.pitch.penalty_area_x + 2.0f > x || z > b.pitch.penalty_area_half_width - 2.0f || there.y > 3.25f || x > goal.line + kThreeRadii || (x > line && z > goal.half_width + 0.3f)) return {};
  const float far = level(he.place, there), way = direction(now, there);

  if (std::optional<Vec3> nearest = beside(now, ball(n + static_cast<int32_t>(s.rate * 0.3f)), he.place)) {
    const float most = std::fabs(nearest->z) <= goal.half_width ? goal.line - kBallRadius : goal.line - kTwoRadii;
    if (std::fabs(nearest->x) > most) nearest->x = with_sign_of(most, nearest->x);
    if (nearest->y > 0.0f && level(now, there) + kFourRadii + (v.marks_before.holds_line ? kTwoRadii : 0.0f) > level(now, *nearest)) p.on_way = goal_width_ > angle(way, to_goal_);
  }
  const Vec3 his = plus(he.place, static_cast<float>(n), he.step);
  if (height_of(10) >= there.y) {
    if (angle(way, from_ball_) < 15.0f || far < 2.0f) {
      float less = x > goal.line ? 4.0f : 0.0f;
      if (p.over_line && z > goal.half_width && std::fabs(next.z) > goal.half_width) less = 35.0f;
      p.runs_past = angle(from_ball_ + 180.0f, direction(his, there)) > 80.0f - less;
      if (s.restart == kFreeKick && s.touch_kind == kShot && x > std::fabs(he.place.x)) p.runs_past = true;
    }
    if (p.on_way) p.runs_past = true;
  }
  if (!near_goal_ && !on_goal_ && (!p.runs_past || level(his, there) > 1.7f)) return {};
  if (!p.runs_past && !p.on_way) return {};
  if (first_ < 0) first_ = n;
  if (far > 5.0f) return {};
  return p;
}

// Where he throws himself: at the ball, and if nobody has it and it is far from him, less far.
void LateBlockSearch::aims(Point& p) {
  const Vec3& there = ball(p.frame);
  Vec3& meets = of_.meets;
  const auto towards = [&](float share) { return Vec3{(there.x * share + he.place.x * (10.0f - share)) / 10.0f, (there.y * share + he.place.y * (10.0f - share)) / 10.0f, (there.z * share + he.place.z * (10.0f - share)) / 10.0f}; };
  const auto measure = [&] { p.far = level(he.place, meets), p.way = direction(he.place, meets); };
  meets = towards(10.0f);
  if (p.over_line && there.y > goal.height + kBallRadius && ball(p.frame + 1).y > goal.height) meets.x = with_sign_of(goal.line - kBallRadius, there.x);
  measure();
  if (p.far <= 2.8f || is_player(b.owner)) return;
  if (p.frame >= in(0.35f)) {
    meets = towards(9.0f);
  } else {
    meets = he.place, meets.y = towards(9.0f).y;
    go(meets, math::wrapped_degrees(p.way), 2.6f);
    p.reaches_out = true;
  }
  measure();
}

// Later than this he need not hurry so. Match frames, not rounded.
float LateBlockSearch::time_for(const Point& p) const {
  const float height = of_.meets.y;
  if (p.far < 0.5f && height > height_of(8) && height_of(10) > height) return s.rate * 0.32f;
  if (p.far < 1.5f && height > height_of(8)) return s.rate * 0.36f;
  if (p.far < 0.5f) return s.rate * 0.38f;
  if (p.far >= 2.4f) return s.rate * (p.reaches_out ? 0.35f : 0.3f);
  return s.rate * (rate > 30 ? 0.33999997f : 0.36999997f);
}

SaveTrial LateBlockSearch::ask(int32_t until) {
  of_.until = until - 1, of_.seen = seen_ball(v.sight, ball(until));
  return try_save(of_, v.trial);
}

LateBlockSearch::Next LateBlockSearch::tries(const Point& p) {
  if (both_close_) of_.close = of_.other_close = true;
  const bool low = height_of(8) > of_.meets.y;
  if (!kept_.any) {
    if (p.frame >= static_cast<int32_t>(time_for(p) + 0.5f)) return Next::stops;
  } else if (p.far > 0.5f) {
    if (low && kept_.why_not == 0 && kept_.spare >= -1 && angle(p.way, s.facing) > 100.0f) return Next::stops;
    if (!turned_ && std::fabs(of_.meets.x) > goal.line - 1.0f) return Next::stops;
  }
  if (gives_up_) return Next::goes_on;
  if (turned_) {
    if (p.frame < in(0.25f)) of_.other_close = true;
  } else if (first_ > 0 && first_ + in(0.12f) < p.frame) {
    if (!kept_.any ? first_ + in(0.5f) <= p.frame : kept_.spare >= -in(0.12f)) return Next::goes_on;
  }
  const SaveTrial t = ask(p.frame);
  if (!t.can) return could_not(p, t);
  could_now(p, t);
  return Next::goes_on;
}

// He could already save it there: then it is only worth it for a ball that he gets to in no other way.
void LateBlockSearch::could_now(const Point& p, const SaveTrial& t) {
  if (!t.out_of_run) {
    if (v.reaction != 0) {
      gives_up_ = true;
      return;
    }
    const float sure = sureness(s.sure);
    if (t.wanted.depth != 2 && p.far > sure + sure) return;
  }
  if (kept_.frame != 0 || (t.wanted.reach > 2 && t.spare >= 0) || p.frame >= in(0.33f)) {
    gives_up_ = true;
  } else if (!t.out_of_run || t.wanted.reach < 2) {
    keep(p, t, 0, 0.0f);
  }
}

void LateBlockSearch::keep(const Point& p, const SaveTrial& t, int32_t why_not, float off) {
  kept_ = {.any = true, .frame = p.frame, .spare = t.spare, .reach = t.wanted.reach, .depth = t.wanted.depth, .why_not = why_not, .meets = of_.meets, .close = of_.close, .other_close = of_.other_close, .off = off};
}

LateBlockSearch::Next LateBlockSearch::could_not(const Point& p, const SaveTrial& t) {
  const int32_t reach = t.wanted.reach, why = t.why_not;
  if (t.clip == anim::kNoClip || reach == 5 || (reach >= 4 && t.spare < -in(0.3f)) || (!on_goal_ && !near_goal_ && t.spare <= -in(0.15f)) || why == kNoSuchSave) return Next::goes_on;
  if (kmh_ < 30.0f && t.spare <= -in(0.1f)) skips_ = true;
  if (reach == 4 && kmh_ < 60.0f && ((why == 0 && t.ball.z > 0.0f) || t.spare < -in(0.22f))) skips_ = true;
  const bool slow = t.speed < 0.9f && reach > 1;
  if (slow) {
    if (kept_.any && why == 0) gives_up_ = true;
    else if (why == 11 || why == 5) gives_up_ = t.spare > 0;
  }
  if (why == 0 && t.spare > 0) return Next::never;

  const float off = level(of_.meets, t.hands);
  if (on_goal_ || near_goal_) {
    if ((why == 3 || why == 10) && off > 0.6f && kept_.any && kept_.why_not == 0 && (off > 1.5f || t.ball.z < -0.5f)) return Next::stops;
  } else {
    if ((why == 3 || why == 4 || why == 10) && (off > 0.3f || (kmh_ < 50.0f && off > 0.1f && t.spare <= -in(0.025f)))) return Next::goes_on;
    if (t.spare < -in(0.2f)) return Next::goes_on;
  }
  if (t.ball.z < -0.4f && kept_.any && why != 0) {   // it is behind him by then
    if (off > ((why == 3 || why == 5 || why == 11) ? 0.4f : 0.7f)) both_close_ = true;
    return Next::goes_on;
  }
  if (slow || first_ <= 0 || (t.spare > 0 && (t.spare > 1 || why != 5))) return Next::goes_on;
  if (waits_for_reaction(t) || !is_possible(p, t, off)) return Next::goes_on;

  if (t.spare >= 0 && static_cast<float>(in(0.12f)) * 1.5f <= static_cast<float>(p.frame) && (t.spare != 0 || !kept_.any) && why != 8 && why != 5 && (why != 3 || t.spare != 0)) {
    if (kept_.any && kept_.why_not == 0 && why == 0) gives_up_ = true;
    return Next::goes_on;
  }
  if (is_better(p, t, off)) keep(p, t, why, off);
  return Next::goes_on;
}

// True: before he can react it does not count, or it shows that he need not throw himself.
bool LateBlockSearch::waits_for_reaction(const SaveTrial& t) {
  if (v.reaction == 0) return false;
  const int32_t slack = 2 * v.reaction / 3 - static_cast<int32_t>(static_cast<float>(in(0.13f)) * (sureness(s.sure) - 1.0f)), after = first_ - t.frames, reach = t.wanted.reach, height = t.wanted.height;
  if (t.spare < -slack || after < -(slack + in(0.09f)) || !(reach > 1 || height > 8 || after > 0)) return false;
  if (t.why_not == 0) {
    if (reach <= 2 && first_ > in(0.15f)) return gives_up_ = true;
    return first_ > in(0.15f) || reach > 3 || height > 8 || after > -in(0.15f);
  }
  if (t.why_not != 5) return true;
  if (reach <= 2 && height <= 8 && after >= 0) return gives_up_ = true;
  if (!(reach > 1 || height > 8 || after > -in(0.02f))) return false;
  if (reach > 2 || height > 8) return true;
  return after > -in(0.1f) ? gives_up_ = true : false;
}

// Whether a save that does not quite come off is one to throw himself into: how late he would be, and how far his hands from the ball, by the reason why it fails.
bool LateBlockSearch::is_possible(const Point& p, const SaveTrial& t, float off) const {
  const int32_t reach = t.wanted.reach, depth = t.wanted.depth, why = t.why_not, n = p.frame;
  const float apart = angle(p.way, direction(he.place, t.hands));
  if ((reach > 1 && apart > 110.0f) || (reach > 3 && apart > 30.0f) || (kept_.any && !t.out_of_run && reach <= 3 && depth <= 1 && off > 0.5f) || (depth >= 2 && (apart > 45.0f || off > 1.0f))) return false;
  if (!t.out_of_run && off > 0.8f && crosses_ >= rate) return false;
  const bool fast = rate > 30;
  switch (why) {
    case 0:
      if (t.spare < -in(0.4f) || (kept_.any && reach > kept_.reach && kept_.spare >= 0)) return false;
      if (turned_ && depth == 2 && crosses_ > rate / 2 && t.spare < -in(0.05f)) return false;
      break;
    case 3:
      if (t.spare < -in(0.4f) || (turned_ && t.spare < -in(0.05f) && crosses_ > rate / 2)) return false;
      break;
    case 4:
      if (depth < 2 || t.spare != 0 || kept_.spare >= -in(0.2f)) return false;
      break;
    case 5: case 11:
      if (t.spare < -in(fast ? 0.09f : 0.12f) && n >= in(fast ? 0.2f : 0.26f)) return false;
      if (t.spare < -in(0.4f) || (t.spare < -in(0.2f) && !t.out_of_run && reach >= 4 && off > 0.6f)) return false;
      if (p.far > 2.0f && angle(p.way, s.facing) > 160.0f) return false;
      if (p.far > 4.0f && (n > in(0.5f) || !on_goal_)) return false;
      if (kept_.any && p.far < 1.5f && n >= in(0.33f)) return false;
      break;
    case 6:
      if (own_kmh_ <= 13.5f ? t.spare < -in(0.09f) : t.spare < -1 && first_ >= in(0.23f)) return false;
      break;
    case 8:
      if (t.spare < -in(0.2f) || of_.meets.y >= height_of(11) + 0.3f || (height_of(2) >= of_.meets.y && n >= in(0.33f)) || t.ball.z > 0.0f) return false;
      break;
    case 10:
      if (t.spare < -in(0.2f) || (turned_ && crosses_ > rate / 2)) return false;
      break;
    default: return false;
  }
  if (runs_out_ && depth >= 2) return true;
  if (t.ball.z > 0.5f && t.spare < -in(0.1f)) return false;
  return !(t.ball.z > 0.0f && why != 5 && t.spare < -in(fast ? 0.15f : 0.18f));
}

bool LateBlockSearch::is_better(const Point& p, const SaveTrial& t, float off) const {
  const int32_t reach = t.wanted.reach, depth = t.wanted.depth, why = t.why_not, was = kept_.why_not, spare = t.spare;
  const float ahead = t.ball.z;
  if (!kept_.any) {
    if (!(spare > -in(0.35f))) return false;
  } else {
    if (why == 6 && depth >= 2) return false;
    if (why != 0 && (was == 0 || was == 3) && (kept_.spare > spare || (kept_.spare == 0 && spare == 0 && off > kept_.off))) return false;
    if (why == 0) {
      if (was == 0 && spare <= -in(0.11f) && v.reaction != 0 && ahead < -0.3f) return false;
      if (height_of(2) > of_.meets.y && p.far < 1.5f && ahead < 0.0f) return false;
    }
    if (was == 0 && kept_.spare > spare) return false;
    if (reach >= 1 && reach <= 3 && ahead < -0.9f && kept_.spare >= -in(0.1f) && std::fabs(ahead) + std::fabs(ahead) > std::fabs(t.ball.x)) return false;
    if (!turned_ && was == 0 && ((kept_.spare >= -in(0.05f) && ahead < -0.5f) || (kept_.spare >= -in(0.12f) && ahead < -1.0f))) return false;
    if (kept_.reach <= 1 && off > 1.0f) return false;
    if (why == 5) {
      if (reach >= 3 || ahead < -0.3f) return false;
      if (was == 5 && kept_.depth == 2 && depth == 2 && kept_.spare == 0 && spare == 0 && off > kept_.off) return false;
    } else if (was == 5 && why == 0 && reach >= 3 && kept_.reach <= 2 && spare <= kept_.spare - in(0.1f)) {
      return false;
    }
    if (was == 0 && kept_.off <= 0.01f && (rate > 30 ? kept_.spare > -in(0.05f) : kept_.spare >= -in(0.05f))) return false;
  }
  const Vec3 own_goal{s.own_goal, 0.0f, 0.0f};
  // The original counts without a sign here: a ball that is over the line within a quarter of a second always comes in.
  if (on_goal_ && crosses_ != 0 && static_cast<uint32_t>(p.frame) < static_cast<uint32_t>(crosses_ - rate / 4) && level(he.place, own_goal) > level(ball(0), own_goal)) return false;
  if (t.out_of_run && (reach >= 4 || is_player(b.owner))) return false;
  if (!on_goal_ && !v.own_touch_last && others_ahead(t)) return false;
  if (kept_.any && crosses_ != 0 && crosses_ <= p.frame + 1 && std::fabs(of_.meets.x) > goal.line - kBallRadius) return false;
  if (!may_handle_ && off > 1.0f) return false;
  return !kept_.any || v.reaction == 0 || (!(ahead < -0.5f) && (reach > 3 || ahead >= -0.2f));
}

// The ball passes the goal, but before that one of the opponents can have it.
bool LateBlockSearch::others_ahead(const SaveTrial& t) const {
  const Arrival& first = b.others_of(v.player)[0];
  const auto crosses = static_cast<float>(crosses_);
  if (!is_player(first.player) || crosses_ == 0 || !(first.frames > crosses) || !(std::fabs(t.ball.x) > 1.0f)) return false;
  const float own = b.frames_of(v.player);
  return t.spare > -in(0.1f) || (crosses > static_cast<float>(in(0.1f)) + own && first.frames > static_cast<float>(in(0.2f)) + own);
}

SaveWays::Late LateBlockSearch::answer() {
  if (!may_begin()) return {};
  own_kmh_ = kmh_from(math::length(he.expected), s.rate);
  to_own_goal_ = std::fabs(he.place.z) < 1.0f || std::fabs(he.place.x) > goal.line ? out_ + 180.0f : math::wrapped_degrees(s.from_own_goal + 180.0f);
  if (!follows_flight()) return {};
  looks_at_himself();
  for (int32_t n = in(0.12f), last = in(0.6f); n < last; ++n) {
    if (skips_) {
      skips_ = false;
      continue;
    }
    std::optional<Point> p = point(n);
    if (!p) continue;
    aims(*p);
    const Next next = tries(*p);
    if (next == Next::never) return {};
    if (next == Next::stops) break;
  }

  // At last whether he could still meet it at the goal line, by the post, whatever the limits say.
  const int32_t frame = in(0.42f);
  const Vec3& there = ball(frame);
  of_.meets = {there.x * 10.0f / 10.0f, there.y * 10.0f / 10.0f, there.z * 10.0f / 10.0f}, of_.late_free = true;
  SaveWays::Late out;
  if (const SaveTrial t = ask(frame + 1); t.can && t.meets_elsewhere) out.frame = frame, out.block.at = of_.meets, out.block.late_free = true;
  else if (kept_.any) out.frame = kept_.frame, out.block.at = kept_.meets;
  else return {};
  if (gives_up_ || (!on_goal_ && ball_kmh(s, 0) < 25.0f)) return {};
  if (out.frame > in(0.25f)) {   // somebody is about to play the ball before that
    const int32_t nearest = nearest_to_ball(b, 1 - side_of(v.player))[0];
    if (is_player(nearest)) {
      const BoardPlayer& other = b.players[static_cast<size_t>(nearest)];
      if (kicks_in_play(other.action) && other.before_touch() && other.rest() < out.frame) return {};
    }
  }
  out.can = true, out.close = kept_.close, out.block.other_close = kept_.other_close;
  return out;
}

}  // namespace

SaveWays::Late judge_late_block(const SaveSituation& s, const SaveJudgeView& v, bool may_handle) { return LateBlockSearch(s, v, may_handle).answer(); }

}  // namespace pes::match
