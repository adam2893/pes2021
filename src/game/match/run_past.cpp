#include "match/run_past.h"

#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/hold_before_line.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/run_rules.h"
#include "match/shape_helpers.h"
#include "match/walk_pace_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kInsidePlay = 13, kGoesInside = 21;   // numbers of a play and of what somebody does in it (open)
constexpr int32_t kPassTouch = 2, kStays = 18;                          // the kind of the last touch; the first number of his manner (open)
constexpr int32_t kLooks = 0, kInside = 1, kStraight = 2;               // RunPastMemory::stage
constexpr int32_t kRuns = 2, kWatches = 3;                              // kinds of action
// Bits of ManOrders::next_648. None of the kinds of runs sets the first four; they come with plays that are not reconstructed.
constexpr int32_t kAwayFromUp = 1, kWithUp = 2, kBesideArea = 4, kIntoArea = 8, kPastBlocker = 16;
constexpr float kWidest = 32.0f, kBehindLine = 5.0f;                    // metres

float whole(const Vec3& step) { return std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z); }

struct RunPast {
  const RunPastSight& p;
  const RunRules r;
  const PitchMeasures& pitch;
  RunPastMemory& memory;
  const int man;
  const int32_t me;
  const ManOrders& orders;
  const Vec3& own;
  const Vec3& ball;                          // where everybody expects it,
  const Vec3& ball_now;                      // and where it is
  const float up, line;                      // their offside line
  const int32_t with_ball;                   // who has it, or is nearest to it

  RunPast(const RunPastSight& s, int n, RunPastMemory& kept)
      : p(s), r(*s.runs), pitch(r.t.pitch), memory(kept), man(n), me(r.mine(n)), orders((*s.runs->before)[at(n)]), own(r.his(n)), ball(r.t.ball), ball_now(r.c.path->point(0).position), up(r.up),
        line(r.w.their_line()), with_ball(RunRules::is_player(r.t.holder) ? r.t.holder : r.t.nearest_to_ball) {}

  bool excepted() const { return r.s.men[at(man)].always_overlaps; }
  bool should_wait() const;
  Vec3 waiting_place() const;
  bool goes_straight(const Vec3& his) const;
  Vec3 open_place(float side) const;
  Vec3 place();
  bool corner(const Vec3& target, Vec3& at_corner) const;
  void way(RunOrder& order);
  int32_t pace() const;
  void manner(RunOrder& order, RunTimes& times) const;
};

// The way for a pass behind the line is not open yet, and nobody else needs him. Somebody who does not run yet would also need an order for it (another caller, 0x1409B22CF).
bool RunPast::should_wait() const {
  if (r.w.touch_kind == kPassTouch && r.m.kick_for == me) return false;
  if (r.through_for(man, true)) return false;
  if (orders.manner[0] == kStays) return false;
  if (pitch.penalty_area_x - 15.0f > up * own.x || !ahead_of(ball.x, own.x, 1.0f, up) || level_squared(own, ball) > 1024.0f || !r.beyond_now(man, -2.5f) || r.opponents_near(me, 8.0f)) return false;
  if ((p.crowds_wing >> man & 1) != 0 && std::fabs(own.z) > pitch.goal_area_half_width) return false;
  if (p.paired[0] == me || p.paired[1] == me) return false;
  const int32_t frames = r.w.frames(0.4f);
  const Vec3 step = r.w.expected(me);
  return ahead_of(offside_line_soon(r.w, frames), along_way(r.w.walker(me), own, frames, std::sqrt(step.z * step.z + step.x * step.x), r.t.rate).x, -5.0f, up);
}

Vec3 RunPast::waiting_place() const {
  Vec3 to{r.line_at_pass(man) - up * 3.5f, 0.0f, sign(own.z - ball.z) * 1.5f + own.z};
  if (std::fabs(own.z) > pitch.half_width - 7.5f) {
    const float way = direction(ball, own);
    if (p.ways.at(way)) to.z = own.z;
  }
  return within(to, pitch, -0.5f);
}

// The man with the ball goes the same way, or he himself or the play wants him to go on.
bool RunPast::goes_straight(const Vec3& his) const {
  const ManOrders::Entry& entry = orders.written[at(orders.newest)];
  const ShapeMan& he = r.t.men[at(man)];
  const bool gave_it = r.t.told(3) && p.had_it_last == me;
  const bool fresh = static_cast<uint32_t>(entry.until - entry.since) < static_cast<uint32_t>(static_cast<int32_t>(r.t.rate) / 6) && (he.has_style(18) || gave_it);
  const bool beside = sign(his.z) == sign(own.z);
  if (RunRules::is_player(with_ball) && beside && fresh && std::fabs(his.z) > std::fabs(own.z) - 6.0f && !excepted()) return true;
  if (r.t.told(3) && beside && fresh && std::fabs(his.z) + 2.0f > std::fabs(own.z)) return true;
  if (!beside && he.has_style(16) && r.w.holder_wishes[1] >= 2) return true;
  if (!r.t.told(5)) return false;
  bool inside = p.play == kInsidePlay;
  for (int n = 0; n < kShapeMen && !inside; ++n) inside = r.on_pitch(n) && p.in_play[at(n)] == kGoesInside && sign(r.his(n).z) == sign(own.z);
  return inside && (std::fabs(own.x - his.x) > 10.0f || std::fabs(own.z - his.z) > 8.0f);
}

// Outside of whoever is ahead of him on this side.
Vec3 RunPast::open_place(float side) const {
  const int32_t he = r.ball_man();
  bool near = false;
  if (RunRules::is_player(he)) {
    const Vec3& his = r.w.place(he);
    near = up * his.x > pitch.penalty_area_x - 8.0f && std::fabs(his.x - r.t.own_lines().front) < 5.0f && pitch.penalty_area_half_width > std::fabs(his.z);
  }
  float out = -1.0f;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && r.on_pitch(n) && up * own.x <= up * r.his(n).x && sign(r.his(n).z) == side) out = std::max(r.his(n).z * side, out);
  Vec3 to{up * kBehindLine + line, 0.0f, (near ? out + 5.0f : out + 10.0f) * side};
  if (sign(ball.z) == side && std::fabs(ball.z) + 10.0f > std::fabs(to.z)) to.z = side * 10.0f + ball.z;
  if (pitch.penalty_area_half_width > side * to.z) to.z = pitch.penalty_area_half_width * side;
  else if (side * to.z > kWidest) to.z = side * kWidest;
  return within(to, pitch, 0.0f);
}

Vec3 RunPast::place() {
  const int32_t flags = orders.next_648;
  const float side = (flags & kAwayFromUp) != 0 ? -up : (flags & kWithUp) != 0 ? up : sign(own.z), pen = pitch.penalty_area_half_width;
  Vec3 to{up * kBehindLine + line, 0.0f, 0.0f};
  if (p.goes_straight) {
    memory.stage = kStraight, to.z = own.z;
    return to;
  }
  if ((flags & kIntoArea) != 0) {
    if (memory.stage == kLooks && (line - own.x) * up < 10.0f) memory.stage = kInside;
    to.z = memory.stage == kInside ? 0.0f : side * pen;
    return to;
  }
  if ((flags & kBesideArea) != 0) {
    const float wide = ball.z * side >= 0.0f ? ramp_up(std::fabs(ball.z), 0.0f, pen) : 0.0f, near = (pen + pitch.goal_area_half_width) * 0.5f;
    to.z = ((((pen + pitch.half_width) * 0.5f - near) * (wide * 100.0f)) / 100.0f + near) * side;
    return to;
  }
  if ((flags & kPastBlocker) != 0 || memory.stage == kStraight) {
    memory.stage = kStraight;
    const float along = up * ball.x, level_with = ramp_up(up * own.x, along - 15.0f, along - 10.0f);
    to.z = between(own.z, sign(own.z) * 8.0f, level_with * 100.0f);
    return to;
  }
  if (memory.stage == kLooks && should_wait()) {
    memory.waits = true;
    return waiting_place();
  }
  if (goes_straight(RunRules::is_player(with_ball) ? r.w.place(with_ball) : Vec3{})) memory.stage = kStraight;
  return open_place(side);
}

// Before the man with the ball he first goes to the outside.
bool RunPast::corner(const Vec3& target, Vec3& to) const {
  if (memory.stage == kInside || memory.stage == kStraight || p.goes_straight) return false;
  const float ball_soon = RunRules::is_player(with_ball) ? r.t.rate * r.w.on_pitch(with_ball).velocity.x + r.w.place(with_ball).x : ball.x;
  const float side = sign(ball_now.z), edge = pitch.half_width - 1.0f;
  if (orders.manner[5] != 0 && ball_soon * up > up * own.x && std::fabs(ball.z) + 5.0f > std::fabs(own.z)) {
    to = {ball.x, 0.0f, ball.z + side * 5.0f};
    if (std::fabs(to.z) > pitch.half_width + 1.0f) to.z = pitch.half_width * side + 1.0f;    // on one side not as far out as on the other, as in the original
  } else if (up * ball_now.x - 10.0f > up * own.x && up * target.x > up * ball_now.x && sign(target.z) == side && std::fabs(ball.z) + 8.0f > std::fabs(own.z) &&
             std::fabs(target.z - ball.z) < 15.0f) {
    to = {(up + up) + own.x, 0.0f, side * 8.0f + ball.z};
    if (std::fabs(to.z) > edge) to.z = edge * side;
  } else {
    return false;
  }
  if (up * own.x > up * ball_now.x && std::fabs(ball_now.z) > std::fabs(own.z)) return false;
  return p.had_it_last != me || excepted();
}

void RunPast::way(RunOrder& order) {
  if (memory.begun != 0 && r.through_for(man, true)) {
    order.keeps_way = true;
    return;
  }
  memory.begun = true;
  if (memory.waits != 0) {
    order.corners = 2, order.corner[0] = own, order.corner[1] = order.target, order.bends = true;
    return;
  }
  const float fast = ramp_up(whole(r.w.expected(me)), r.w.metres_at(22.5f) * 0.8f, r.w.metres_at(12.9f) * 0.8f);
  const auto frames = static_cast<int32_t>(r.t.rate * (fast * 0.3f + 0.1f) + 0.5f);
  order.corner[0] = plus(own, static_cast<float>(frames), r.w.on_pitch(me).velocity);
  order.corners = corner(order.target, order.corner[1]) ? 3 : 2;
  order.corner[at(order.corners - 1)] = order.target;
  order.arrives_by = memory.stage == kInside ? math::wrapped_degrees(sign(ball_now.z) * up * 45.0f + r.w.up_way()) : r.w.up_way();
}

int32_t RunPast::pace() const {
  if (memory.stage == kInside) return RunRules::is_player(r.t.holder) ? 4 : 3;
  const int32_t he = r.ball_man();
  if (memory.stage == kStraight || !RunRules::is_player(he)) return 4;
  const Vec3& his = r.w.place(he);
  // The original takes the distance from the list of each player's neighbours. In his own list he does not stand, and it then reads the last entry, which is empty: 0 metres.
  const float far = he == me ? r.w.pitch->near[at(he)][at(r.t.side)].back().distance_squared : level_squared(his, own);
  if (std::sqrt(far) < 10.0f) return 4;
  if (sign(his.z) == sign(own.z)) {
    int others = 0;                          // also those who are not on the pitch, a fault of the original
    for (int n = 0; n < kShapeMen; ++n) {
      const Vec3& q = r.w.place((1 - r.t.side) * kShapeMen + n);
      others += up * his.x <= up * q.x && sign(q.z) == sign(his.z) && std::fabs(q.z) > std::fabs(his.z) - 3.0f;
    }
    if (others <= 1) return 4;
  }
  const float turned_by = std::fabs(turn(r.w.on_pitch(he).facing, wrapped_degrees(r.w.pitch->bearing[at(he)][at(me)])));
  if (turned_by > 70.0f && r.t.holder == he && std::fabs(r.t.own_lines().front - his.x) > 5.0f && up * own.x > his.x * up - 10.0f) return 3;
  return up * own.x > up * his.x && angle(r.w.on_pitch(he).facing, r.w.pitch->bearing[at(he)][at(me)]) > 60.0f ? 3 : 4;
}

void RunPast::manner(RunOrder& order, RunTimes& times) const {
  if (memory.waits != 0) {
    const float left = r.s.men[at(man)].way_left;
    PaceRules slow(r.w, man, order.target, times);
    slow.pace = left < 1.2f ? 1 : left < 2.5f ? 2 : 3;
    slow.mind_offside();
    order.pace = slow.pace, order.action = r.beyond(man, 1.5f) ? kRuns : kWatches, order.style = order.pace <= 2 ? 2 : 8;
    order.looks_at = own;
    go_on(order.looks_at, turned_towards(r.w.up_way(), direction(own, ball), 45.0f), 10.0f);
    if (r.beyond(man, 1.5f)) order.looks_at = {0.0f, -1.0f, 0.0f};
    return;
  }
  order.pace = (r.t.lines[at(1 - r.t.side)].back - own.x) * up < 0.0f || pitch.penalty_mark_x - own.x * up < 0.0f ? 3 : pace();
  hold_before_line(r, man, order.keeps_way ? r.w.walker(me) : laid_way(order), order.pace);
  order.action = kRuns, order.style = 8, order.looks_at = looks_on_run(r.c, man, order.target);
}
}  // namespace

Walker laid_way(const RunOrder& order) {
  if (order.corners < 2) {
    Walker none;
    none.way_end = {0.0f, -1.0f, 0.0f};      // as the original leaves a way that it has emptied
    return none;
  }
  WayPlan plan;
  plan.corners = order.corners, plan.corner = order.corner, plan.arrives_by = order.arrives_by;
  return on_new_way(way_points(plan));
}

Vec3 looks_on_run(const CloserSight& c, int man, const Vec3& target) {
  const WalkSight& w = c.around();
  const ShapeSight& t = c.team();
  const int32_t me = t.player(man);
  const Vec3& own = w.place(me);
  if (w.walker(me).pace <= 1) return t.ball;
  float to_ball = direction(own, t.ball);
  const float way = direction(own, target), up = w.up_way();
  if (RunRules::is_player(t.holder) && whole(w.expected(t.holder)) > w.metres_at(22.5f) * 0.7f) {
    Vec3 soon = c.path->point(0).position;
    go_on(soon, direction(w.place(t.holder), w.walker(t.holder).way_end), 5.0f);
    to_ball = direction(own, soon);
  }
  const float off = std::fabs(turn(way, to_ball));
  if (off < 90.0f) return t.ball;
  const float away = wrapped_degrees(wrapped_degrees(to_ball) + 180.0f), side = sign(turn(away, up));
  if (off < 140.0f && sign(turn(away, way)) == side) {
    const float next = direction(own, next_on_way(w.walker(me)));
    if (std::fabs(turn(next, to_ball)) < 140.0f && sign(turn(away, next)) == side) return t.ball;
  }
  float look = wrapped_sum(away, side * 105.0f);
  if (std::fabs(turn(way, look)) > 165.0f) look = wrapped_degrees(side * 165.0f + way);
  if (std::fabs(turn(up, look)) >= 90.0f && std::fabs(turn(up, way)) < 25.0f) return t.ball;
  Vec3 to = own;
  go(to, look, 10.0f);
  return to;
}

RunOrder run_past(const RunPastSight& sight, int man, RunPastMemory& memory, RunTimes& times) {
  RunPast run(sight, man, memory);
  RunOrder order;
  order.target = run.place();
  run.way(order);
  run.manner(order, times);
  return order;
}

}  // namespace pes::match
