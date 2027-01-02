#include "match/stand_behind.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/cover.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/walk_pace_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::turn;
using math::ramp_down;
using math::ramp_up;

namespace {

constexpr int32_t kRuns = 2, kWatches = 3, kSprint = 4;                      // kinds of action; a pace
constexpr int32_t kToBall = 58;                                             // a task
constexpr int32_t kNoStyle = 8;
constexpr float kSprints = 12.9f, kRunsFast = 22.5f, kJogs = 32.7f;          // seconds for 100 metres
constexpr size_t i(int32_t n) { return static_cast<size_t>(n); }

float metres_of(const Vec3& v) { return std::sqrt(v.y * v.y + v.x * v.x + v.z * v.z); }

// The rules of his pace, after those that he shares with a man who holds the shape.
struct Behind : PaceRules {
  const CloserSight& c;
  const Vec3& ball;                          // where everybody expects it
  const float home, back;                    // the way to his own goal; the last line of his team

  Behind(const CloserSight& sight, int m, const Vec3& to, RunTimes& run) : PaceRules(sight.around(), m, to, run), c(sight), ball(t.ball), home(s.home_way()), back(t.own_lines().back) {}

  int32_t first() const {                    // the own man who goes at the ball; 255: nobody
    const auto he = std::ranges::find(t.men, kToBall, &ShapeMan::task);
    return he == t.men.end() ? kNobodyInShape : t.player(static_cast<int>(he - t.men.begin()));
  }
  bool high() const { return t.real_ball.y > 1.5f && angle(home, math::direction_degrees(t.ball_velocity)) < 75.0f; }
  bool opponent_comes() const;               // 0x1409C9180
  void before_ball_is_there();               // 0x1405BD990
  void leave_no_gap();                       // 0x1409C72C0
  void outermost_hurries();                  // 0x1409C7740
  void let_ball_come();                      // 0x1409C7920
  void hurry_back();                         // 0x1409C7500
  void get_out_of_way();                     // 0x1409C7C20
  bool first_is_passed() const;              // 0x1409C8460
};

// The one with the ball, or who gets it, comes at the own goal, and is nearly as near to the place as he is.
bool Behind::opponent_comes() const {
  const int32_t whom = is_player(t.holder) ? t.holder : is_player(t.receiver) ? t.receiver : t.other_nearest;
  if (!is_player(whom)) return false;
  const PitchPlayer& other = s.on_pitch(whom);
  const float metres = level(p, target), ball_up = up * ball.x;
  const float near = std::fmax(ramp_down(ball_up, 10.0f - t.pitch.penalty_area_x, -10.0f), ahead(back, ball.x, 7.0f) ? ramp_down(std::fabs(ball.x - back), 7.0f, 16.0f) : 0.0f);
  const int32_t as = s.walker(whom).pace;
  const bool comes = angle(home, other.facing) <= (near >= 0.3f ? 90.0f : 75.0f) && (as > 2 || (near >= 0.3f && metres >= 2.0f));
  if (!comes && (!ahead(ball.x, p.x, 1.8f) || near < 0.85f)) return false;
  const Vec3 step = s.expected(whom);
  const float fast = ramp_up(std::sqrt(step.x * step.x + step.y * step.y + step.z * step.z), s.metres_at(kJogs), s.metres_at(kSprints) * 0.8f);
  const bool last_row = defends.row == 0;
  if (level(other.position, target) - (last_row ? 5.5f : 3.5f) * fast > (last_row ? 6.0f : 4.0f) * near + metres) return false;
  return !(ahead(t.own_lines().middle, ball.x, -3.0f) && std::fabs(turn(s.moves_to(whom), direction(other.position, target))) > 100.0f);
}

// He need not be there before the ball could be, played on by the one who gets it.
void Behind::before_ball_is_there() {
  if (pace <= 1) return;
  const Vec3& v = t.ball_velocity;
  const float speed = std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z) / t.rate;
  const int32_t flies = speed > 0.0f ? whole(level(t.real_ball, ball) / (speed * 0.6f)) : 10000;
  float passed_on = s.metres_at(kRunsFast);
  if (is_player(t.holder) && metres_of(s.expected(t.holder)) > passed_on * 0.7f) passed_on = s.metres_at(kSprints);
  const int32_t arrives = flies + static_cast<int32_t>(t.rate) / 2 + static_cast<int32_t>(level(ball, target) / passed_on);
  if (arrives < 0) return;
  while (pace != 1) {
    const int32_t slower = pace - 1;
    if (frames_to(slower) >= (slower == pace_now() ? 30 : 0) + arrives) break;
    pace = slower;
  }
}

void Behind::leave_no_gap() {
  if (pace >= kSprint || squared < 25.0f) return;
  const int32_t one = first();
  if (!is_player(one) || std::fabs(turn(home, direction(ball, s.place(one)))) < 93.0f) return;
  if (!ahead(back, ball.x, 0.0f) || s.mates_in_fan(ball, home, 90.0f, std::fabs(back - ball.x) + 5.0f, false) == 0) ++pace;
}

// The outermost man of a row, or the only one, when he has to go across the pitch to the side of the ball.
void Behind::outermost_hurries() {
  if (pace >= kSprint || squared < 25.0f) return;
  if (std::fabs(turn(way, turn(90.0f, direction(p, ball)) <= 0.0f ? 0.0f : 180.0f)) > 55.0f) return;
  const int32_t men = shape.rows[0][i(defends.row)].men;
  const float side = up * ball.z;
  if (men <= 1 || (defends.from_left == 0 && side < 0.0f) || (defends.from_left == men - 1 && side >= 0.0f)) ++pace;
}

// He goes back with the ball behind him, and crosses its way in time also when he goes slower.
void Behind::let_ball_come() {
  if (pace <= 1 || !ahead(p.x, ball.x, 3.0f) || std::fabs(turn(s.up_way(), way)) < 135.0f || std::fabs(turn(direction(ball, target), way)) > 45.0f) return;
  const std::optional<Vec3> foot = foot_on(ball, target, p);
  if (!foot || foot->y < 0.0f || t.real_ball.y > 0.5f) return;
  int32_t arrives = 0;
  if (!is_player(t.holder)) {
    const Vec3& v = t.ball_velocity;
    const float speed = std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z) / t.rate;
    arrives = speed <= 0.0f ? 1000 : whole(level(t.real_ball, ball) / (speed * 0.6f));
  }
  arrives += static_cast<int32_t>(level(ball, *foot) / s.metres_at(kSprints));
  if (static_cast<int32_t>(level(p, *foot) / s.metres_at(kRunsFast)) + s.frames(0.2f) <= arrives) --pace;
}

void Behind::hurry_back() {
  const bool last_row = defends.row == 0;
  if (pace < kSprint && std::fabs(turn(home, way)) < 60.0f && squared > square(last_row ? 2.0f : 4.0f) && std::fabs(turn(home, direction(p, ball))) < (last_row ? 145.0f : 115.0f)) ++pace;
}

void Behind::get_out_of_way() {
  if (pace >= kSprint) return;
  const int32_t one = first();
  if (is_player(one) && level_squared(p, s.place(one)) <= 12.25f && angle(home, way) <= 110.0f && squared >= 3.2399998f) ++pace;
}

// The first man does not stand between the ball and the goal, and one of the last row comes from the side.
bool Behind::first_is_passed() const {
  if (pace >= 3 || defends.row != 0 || squared < 1.8f) return false;
  const float aside = angle(home, way);
  if (aside < 30.0f || aside > 130.0f) return false;
  const int32_t one = first();
  return is_player(one) && !is_goal_side(c, one % 11, false);
}

Behind paced(const CloserSight& sight, int man, const Vec3& target, RunTimes& times) {
  Behind h(sight, man, target, times);
  h.start();
  const bool comes = h.opponent_comes(), high = h.high();
  if (!high && h.pace >= 3) h.before_ball_is_there();
  h.leave_no_gap(), h.outermost_hurries();
  if (!high) h.let_ball_come();
  if (comes) h.hurry_back();
  h.get_out_of_way();
  if (h.pace >= 3) h.go_with_ball();
  h.keep_last_line(true);
  if (h.first_is_passed()) ++h.pace;
  if (!comes) h.pace = std::min(h.pace, 3);
  if (h.defends.row != 2) h.pace = std::max(h.pace, holding_pace(h.s, man, target, times));
  return h;
}

}  // namespace

int32_t covering_pace(const CloserSight& sight, int man, const Vec3& target, RunTimes& times) { return paced(sight, man, target, times).pace; }

bool may_watch(const CloserSight& sight, int man, const Vec3& target, int32_t pace) {
  const WalkSight& w = sight.around();
  const ShapeSight& t = sight.team();
  const int32_t me = t.player(man);
  const float up = t.up, home = w.home_way(), back = t.own_lines().back;
  const Vec3 &own = w.place(me), &ball = t.ball;
  const bool watches = w.walker(me).action == kWatches;
  const float more = watches ? 1.0f : 0.0f, turned = watches ? 5.0f : 0.0f, squared = level_squared(own, target), way = direction(own, target);
  if (pace <= 2) {
    const float from_look = angle(way, direction(own, sight.looks_at[i(me)]));
    if (45.0f - turned > from_look) return false;
    if (from_look > 65.0f - turned) return true;
  }
  const bool near = square(more + 4.0f) > squared;
  if (near && std::fabs(turn(home, math::wrapped_degrees(direction(ball, own)))) < 35.0f) return true;
  if (in_fan(own, ball, home, 110.0f, 8.0f, 0.0f) && ahead_of(own.x, ball.x, 2.5f, up) && near) return true;
  const float close = ahead_of(back, ball.x, 0.0f, up) ? ramp_down(std::fabs(ball.x - back), 0.0f, 12.0f) : 1.0f;
  if (square((3.0f - (close + close)) + more) > squared) return true;
  if (turned + 45.0f > std::fabs(turn(w.up_way(), way)) && square(more + 6.0f) > squared) return true;
  const float from_ball = level(ball, target), mine = level(own, target) / w.metres_at(kRunsFast), its = from_ball / w.metres_at(kSprints);
  if (its > mine && std::fabs(mine - its) > 60.0f - (watches ? 10.0f : 0.0f)) return true;
  if (const int32_t whom = is_player(t.holder) ? t.holder : t.receiver; is_player(whom)) {
    const float to_ball = level(own, ball);
    const auto seen_within = [&](float degrees) {
      return turned + degrees > std::fabs(turn(direction(w.place(whom), sight.looks_at[i(whom)]), w.pitch->bearing[i(whom)][i(me)]));
    };
    if (ahead_of(back, ball.x, 10.0f - more, up)) {
      if ((more + 7.0f > from_ball || more + 7.0f > to_ball) && seen_within(40.0f)) return true;
    } else if (!ahead_of(ball.x, own.x, more, up) && (more + 5.0f > from_ball || more + 7.0f > to_ball) && seen_within(20.0f)) {
      return true;
    }
  }
  const float to_ball = direction(own, ball);
  if (std::fabs(turn(way, home)) < 35.0f && std::fabs(turn(math::wrapped_degrees(to_ball), way)) > 150.0f && from_ball < 4.5f) return true;
  // 0x1409C8F50: beside the ball before the own goal.
  const PitchMeasures& pitch = t.pitch;
  if (pace >= 4 || std::fabs(ball.z) > (pitch.penalty_area_half_width - pitch.goal_area_half_width) * 50.0f / 100.0f + pitch.goal_area_half_width + more || up * ball.x > 7.0f - pitch.penalty_area_x + more) return false;
  if (level_squared(own, ball) > square(more + 7.5f) || squared > square(more + 7.5f) || ahead_of(ball.x, own.x, more, up)) return false;
  return 92.0f - (watches ? 2.0f : 0.0f) <= std::fabs(turn(to_ball, way));
}

bool heads_off(const CloserSight& sight, int man, const Vec3& target) {
  const WalkSight& w = sight.around();
  const ShapeSight& t = sight.team();
  const int32_t me = t.player(man);
  const Vec3 &own = w.place(me), &ball = t.ball;
  if (is_player(t.holder) || ahead_of(t.own_lines().back, own.x, 7.0f, t.up) || ahead_of(ball.x, own.x, 2.0f, t.up) || level_squared(own, ball) > 400.0f || sight.path->point(0).position.y < 1.8f) return false;
  if (angle(w.home_way(), math::direction_degrees(t.ball_velocity)) > 75.0f) return false;
  return !(metres_of(w.expected(me)) > w.metres_at(kRunsFast) * 0.7f && w.walker(me).pace >= 3 && w.walker(me).action == kRuns && angle(w.home_way(), direction(own, target)) < 55.0f);
}

std::optional<Vec3> looks_heading_off(const CloserSight& sight, int man, const Vec3& target) {
  if (!heads_off(sight, man, target)) return {};
  const ShapeSight& t = sight.team();
  Vec3 look = sight.around().place(t.player(man));
  go(look, look.z - t.ball.z <= 0.0f ? 0.0f : 180.0f, 10.0f);
  return look;
}

int32_t covering_style(const CloserSight& sight, int man, const CloserOrder& order) {
  if (heads_off(sight, man, order.target)) return 0;
  if (order.action != kWatches && order.pace >= 3) return kNoStyle;
  const ShapeSight& t = sight.team();
  const int32_t me = t.player(man), now = sight.players[i(me)].style;
  const Vec3& own = sight.around().place(me);
  const float from_ball = level_squared(own, t.ball);
  if (level_squared(own, order.target) > square((now == kNoStyle ? 0.0f : 2.0f) + 7.0f)) return kNoStyle;
  if (square((now == 1 ? 1.5f : 0.0f) + 12.0f) > from_ball) return 1;
  return square((now == 2 ? 1.5f : 0.0f) + 18.0f) > from_ball ? 2 : kNoStyle;
}

CloserOrder stand_behind(const CloserSight& sight, int man, RunTimes& times) {
  const WalkSight& w = sight.around();
  const Vec3& own = w.place(w.player(man));
  CloserOrder order;
  order.target = w.men[i(man)].told;
  const float squared = level_squared(own, order.target);
  if (squared > 1.0f) order.corner = {own, order.target}, order.corners = 2;
  Behind h = paced(sight, man, order.target, times);
  order.action = kRuns;
  if (may_watch(sight, man, order.target, h.pace)) {
    order.action = kWatches;
    if (squared < 9.0f && h.pace > 1 && !h.first_is_passed()) --h.pace;
    h.pace = std::min(spared_pace(w, man, order.target, h.pace), 3);
  }
  order.pace = h.pace;
  order.early = squared < 4.0f;
  order.looks_at = looks_heading_off(sight, man, order.target).value_or(looks_without_ball(sight, man));
  order.style = covering_style(sight, man, order);
  return order;
}

}  // namespace pes::match
