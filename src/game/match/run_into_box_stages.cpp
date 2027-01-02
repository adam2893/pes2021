// When a man who runs into the box goes over from one thing to the next. Source: PES2021.exe 1.01.00, 0x14098F780 and what it calls.
#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/hold_before_line.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/run_into_box_rules.h"
#include "match/shape_turnover.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kDribbles = 4;                       // a kind of action
constexpr float kShotSpeed = 20.8333f;                 // metres a second of a ball that somebody might cut off
// A way of two points, just laid.
Walker straight_way(const Vec3& from, const Vec3& to) {
  WayPlan plan;
  plan.corners = 2, plan.corner[0] = from, plan.corner[1] = to;
  return on_new_way(way_points(plan));
}
}  // namespace

// What is going on.

// 0x140985A80; not asked whether he is on the pitch
int BoxRun::mate_at_post() const {
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && goes_in_too(n) && r.post(n) < CrossPost::behind) return n;
  return RunRules::kNone;
}
// 0x14098A700
bool BoxRun::has_mate_at_post() const {
  const int mate = mate_at_post();
  return mate != RunRules::kNone && (r.post(mate) == 1 || r.post(mate) == 3) && m.post != CrossPost::behind;
}
// He and another one change their places before the goal, and he gets by in time. 0x14098D600
bool BoxRun::crosses_mate(int32_t stage) const {
  if (m.post != 1 && m.post != 3) return false;
  const int mate = mate_at_post();
  if (mate == RunRules::kNone) return false;
  const Vec3& his = r.his(mate);
  if (metres_to(r.mine(mate)) > 100.0f || std::fabs(own.z - his.z) < 1.5f) return false;
  const float x = sign(ball_now.x) * pitch.goal_area_x, side = m.post == 3 ? -sign(ball_now.z) : sign(ball_now.z), z = side * pitch.goal.half_width;
  const std::optional<Vec3> cross = ways_cross(own, {x, 0.0f, z}, his, {x, 0.0f, -z});
  if (!cross) return false;
  const float sprint = w.metres_at(12.9f);
  return level(own, *cross) / sprint <= static_cast<float>(stage == BoxStage::goes_in ? 50 : 60) + level(his, *cross) / sprint;
}

// 0x140643000
Vec3 BoxRun::before_mark() const {
  const float mark = pitch.penalty_mark_x;
  if (along() > mark) return own;
  return ways_cross(own, on_from(own, w.kept->to_goal(me, up), 1000.0f), {up * mark, 0.0f, 1000.0f}, {up * mark, 0.0f, -1000.0f}).value_or(Vec3{up * mark, 0.0f, own.z});
}

// Nobody of the team has the ball well enough to cross it. 0x1406463A0
bool BoxRun::ball_is_lost() const {
  if (is_player(t.holder)) return false;
  const int32_t by = w.at_ball;
  if (!is_player(by)) return true;
  const float edge = pitch.penalty_area_x;
  if (!(along() > edge + 1.5f || ahead(ball.x, own.x, 3.0f) || !ahead(r.line, ball.x, -5.0f))) {
    const auto others = r.ordered_others(w.kept->goal(up).along);
    const auto before_ball = [&](int32_t p) { return is_player(p) && ball_along() <= up * w.place(p).x && (in_fan(w.place(p), ball, up_way, 360.0f, 4.0f, 0.0f) || in_fan(w.place(p), ball, up_way, 60.0f, 100.0f, 0.0f)); };
    if (std::ranges::none_of(others, before_ball)) return false;
  }
  if (edge > ball_along() && (along() > ball_along() || up * their_back > ball_along())) return true;
  const float far = w.kept->squared[at(by)];
  if (far < 16.0f && ball_now.y < 1.2f) return false;
  if (far > 225.0f && w.at_ball_frames > t.rate + 0.5f) {
    if (ahead(r.line, own.x, -5.0f)) return true;
    if (runs_offside(r, man, straight_way(own, on_from(own, w.kept->to_goal(me, up), 20.0f)), 2, -4.0f)) return true;
  }
  if (edge - 5.5f > along() || !ahead(r.line, own.x, -5.0f) || !ahead(ball.x, own.x, -2.5f)) return false;
  return ball_along() <= edge;
}
// Three of the team are in there already, and one of them waits. 0x140646950
bool BoxRun::edge_is_held() const {
  if (r.post(man) != CrossPost::behind || ball_along() > pitch.penalty_area_x - 2.0f) return false;
  int goes = 0;
  bool waits = false;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!r.on_pitch(n) || !goes_in_too(n)) continue;
    ++goes, waits = waits || (n != man && stage_of(n) == BoxStage::waits);
  }
  return goes >= 3 && waits;
}
// 0x140646190
bool BoxRun::holder_turns_away() const {
  if (ball_along() > pitch.penalty_area_x || !is_player(t.holder)) return false;
  const float facing = w.on_pitch(t.holder).facing, off = off_up(facing);
  if (off_up(w.moves_to(t.holder)) < 90.0f || off < 90.0f) return false;
  if (off > 165.0f) return true;
  const float way = direction(ball, before_mark());
  return !is_open(way) || std::fabs(turn(facing, way)) > 82.0f;
}

// He stands so that the man with the ball, who is through at the side, can play it back to him. 0x140643630
bool BoxRun::can_be_cut_back_to() const {
  const int32_t by = t.holder;
  if (!is_player(by)) return false;
  const bool sent = t.told(7) || r.s.into_box_before[at(man)];
  const float edge = pitch.penalty_area_x;
  if (edge - (sent ? 15.0f : 10.0f) > ball_along() || std::fabs(own.x - ball.x) > (sent ? 14.0f : 8.0f) || along() > edge || off_up(direction(ball, own)) < 55.0f) return false;
  if (w.kept->squared[at(by)] > 1.69f || off_up(w.on_pitch(by).facing) > 35.0f) return false;
  if (r.guarded(by, w.kept->to_goal(by, up), 80.0f, 4.0f, true) || r.opponents_near(by, 1.0f)) return false;
  if (w.walker(by).action != kDribbles) return true;
  const float flies = across(r.c.path->velocity) / t.rate;
  return !(b.holder_since < w.frames(0.2f) || (flies > w.metres_at(32.7f) && flies > across(w.expected(by))));
}

// 0x140646B30
bool BoxRun::cross_comes() const {
  const int32_t by = r.own_at_ball();
  if (!is_player(by)) return false;
  const Walker& he = w.walker(by);
  if (he.action == kLongKick) return true;
  const float line = r.line, edge = pitch.penalty_area_x, x = ball_along(), wide = std::fabs(ball.x);
  if (edge - 10.0f > up * line || ball_is_lost()) return false;
  const Vec3& from = w.place(by);
  const float runs = across(w.expected(by)), goes = w.moves_to(by), off = off_up(goes), facing = w.on_pitch(by).facing;
  if (wide > edge && he.pace == 4 && runs > per_frame(10.0f, t.rate)) return true;
  if (pitch.penalty_mark_x <= x && per_frame(8.0f, t.rate) <= runs && off <= 45.0f) return true;
  if (ahead(line, ball.x, -2.0f) && runs > w.metres_at(12.9f) * 0.7f && off < 55.0f && !r.guarded(by, up_way, 80.0f, 9.0f, true)) return true;
  const float aside = std::fabs(turn(ball_now.z <= 0.0f ? 0.0f : 180.0f, facing));      // from the way to the middle
  if (wide > pitch.goal.line - 7.0f && aside < 120.0f && off < 55.0f) return true;
  if (level_squared(from, he.way_end) > 4.0f) {
    const float to = direction(from, he.way_end);
    if (std::fabs(turn(goes, to)) > 120.0f || std::fabs(turn(facing, to)) > 120.0f) return false;
  }

  const int32_t post = r.post(man);
  const bool early = t.told(7) || post == CrossPost::edge;
  const float way = direction(from, before_mark());
  if (edge > x && std::fabs(turn(way, facing)) > 100.0f) return false;
  if ((r.s.into_box_before[at(man)] || early) && ahead(line, own.x, -5.0f) && edge - 8.0f <= along() && t.holder == by && off_up(w.on_pitch(me).facing) <= 85.0f && w.run_frames >= w.frames(0.4f) &&
      is_open(way))
    return !r.guarded(by, way, 60.0f, 2.5f, true);
  if (!early && (r.guarded(by, up_way, 90.0f, 3.5f, true) || r.guarded(by, way, 55.0f, 6.5f, true) || r.guarded(by, way, 70.0f, 4.5f, true) || r.guarded(by, way, 110.0f, 1.5f, true))) return false;
  if (aside > 135.0f) return false;
  if (off > 85.0f && !ahead(up * edge, ball.x, 2.0f) && (aside > 90.0f || level_squared(own, ball) > 1024.0f || off > 135.0f)) return false;
  if (!early && !ahead(up * edge, ball.x, -5.0f) && r.opponents_near(by, 2.0f)) return false;
  if (!(edge - 5.0f <= wide || post == CrossPost::edge)) {
    if (!is_player(t.holder) || (!early && w.run_frames < w.frames(0.8f))) return false;
    if (ahead(ball.x, own.x, 5.0f)) {
      const bool goes_in = stage_of(man) >= BoxStage::past_marker;
      if (runs_offside(r, man, goes_in ? w.walker(me) : straight_way(own, on_from(own, w.kept->to_goal(me, up), 20.0f)), goes_in ? 2 : 3, -4.0f)) return false;
    }
  }
  if (along() > x && std::fabs(own.x - ball.x) > 4.0f && edge - 7.0f > x && post != CrossPost::edge && !can_be_cut_back_to()) return false;
  if (x < 16.0f || edge_is_held()) return false;
  if (edge - 12.0f > x && std::fabs(own.z - ball.x) > 10.0f && along() > x) {             // z against x: a fault of the original
    int waits = 0;
    for (int n = 0; n < kShapeMen; ++n) waits += n != man && r.on_pitch(n) && goes_in_too(n) && stage_of(n) == BoxStage::waits && along() <= up * r.his(n).x;
    if (waits >= 2) return false;
  }
  return true;
}

// 0x1405A7D10
bool BoxRun::short_pass_for_him() const {
  constexpr int32_t kShort = 0;
  const auto plays = [](int32_t action) { return action == 9 || action == 31 || action == 37 || action == 41; };
  const int32_t by = r.ball_man();
  if (!is_player(by)) return false;
  if (by / kShapeMen != t.side) return false;          // whoever of the others has it gives nobody of this team a pass (RunMan knows only the own men)
  const RunMan& gives = r.s.men[at(by % kShapeMen)];
  if (gives.kicks_how != kShort) return false;
  if (gives.kicks_for == me || (plays(gives.next_action) && r.m.players[at(by)].kicks_to == me)) return true;
  if (!plays(w.walker(by).action)) return false;
  for (const int n : r.ordered(w.kept->squared)) {
    if (n == RunRules::kNone || r.mine(n) == by) continue;
    const int32_t q = r.mine(n);
    if (std::fabs(turn(wrapped_degrees(w.pitch->bearing[at(by)][at(q)]), r.c.players[at(by)].sends_to)) < 25.0f && w.pitch->distance_squared(by, q) < 400.0f) return q == me;
  }
  return false;
}

// How many frames a ball needs that is played high. 0x14069B0A0 with 0x14069AF80
int32_t BoxRun::flight(const Vec3& to) const {
  const float far = level(ball_now, to), low = ramp_up(far, 15.0f, 35.0f) * 50.0f + 45.0f, high = std::min(108.0f, ramp_up(far, 7.0f, 15.0f) * 22.0f + (low + 8.0f));
  const float slowest = per_frame(low, t.rate), brakes = 300.0f / (t.rate * 3600.0f);
  float speed = between(slowest, per_frame(high, t.rate), 60.0f);
  int32_t frames = 1;
  for (float gone = speed; gone < far; gone += speed, ++frames) {
    if (std::fabs(gone - far) < 0.5f) break;
    speed -= brakes;
    if (speed < 0.0f) return 100000;
  }
  return frames;
}
// 0x140655760 with 0x140653480
int32_t BoxRun::runs_there(int mate, const Vec3& to) const {
  const int32_t he = r.mine(mate), action = w.walker(he).action;
  const float far = level_squared(w.place(he), ball);
  int32_t start = w.frames(far < 196.0f ? 0.28f : far < 676.0f ? 0.35f : 0.38f);
  if (one_of(action, {8, 9, 31, 32, 37, 38, 41, 42})) start = std::max(r.m.players[at(he)].touch - r.m.players[at(he)].played, 0);
  const Vec3 goes = w.expected(he);
  return r.frames_to(he, to, along_way(w.walker(he), w.place(he), start, std::sqrt((goes.y * goes.y + goes.x * goes.x) + goes.z * goes.z), t.rate));
}

// The changes.

// He is too early for the cross and had better come back a little first. 0x14098C8C0
bool BoxRun::can_drop_back(const Vec3& to) const {
  constexpr float kFar = 10000.0f;
  const float mark = pitch.penalty_mark_x, line = pitch.goal_area_x;
  if (mark > along() || std::fabs(own.z) > pitch.goal_area_half_width) return false;
  const int32_t by = w.at_ball;
  if (!is_player(by) || w.walker(by).action == kLongKick) return false;
  const RunMan& gives = r.s.men[at(by % kShapeMen)];
  if (gives.last_order == kCrossWork || gives.dribbles_how == 2 || gives.dribbles_how == 3) return false;
  const float way = direction(own, to);
  if (off_up(way) > 92.0f) return false;
  if (along() > line) return true;
  if (metres_to(by) < 289.0f) return false;
  const std::optional<Vec3> meets = crossing(own, on_from(own, way, kFar), {up * line, 0.0f, 1000.0f}, {up * line, 0.0f, -1000.0f});
  if (!meets || std::fabs(meets->z) > pitch.goal_area_half_width + 7.0f) return false;
  if (runs_there(man, *meets) + w.frames(0.7f) > flight(*meets) + r.frames_to_play(man, by)) return false;
  const bool sees_it = along() <= mark + 1.5f || off_up(direction(ball, own)) >= 80.0f || std::fabs(own.x - ball.x) <= 3.5f;
  return !(sees_it && cross_comes() && line + 1.0f > along());
}
// He runs to the goal at least as fast as the last man of the others, and is past the line. 0x14098A460
bool BoxRun::faster_than_last() const {
  if (!r.beyond(man, 0.3f)) return false;
  const int32_t last = last_two(w, 1 - t.side).first;
  if (!is_player(last) || off_up(moves) > 80.0f) return false;
  const float his = w.moves_to(last);
  return off_up(his) > 80.0f || math::table_sine(his, 1.0f) * across(w.expected(last)) <= math::table_sine(moves, 1.0f) * speed;
}
// The man with the ball is not as far yet, or cannot do anything for him: he waits before the box. 0x14098CCF0
bool BoxRun::should_wait() const {
  if (r.through_for(man, true) || r.cross_for(man)) return false;
  if (r.ball_man() == me || std::fabs(ball.x) > pitch.goal.line - 7.0f) return false;
  if (along() > ball_along() && std::fabs(own.x - ball.x) > 18.0f && pitch.penalty_area_x - 15.0f > ball_along()) return true;
  if (ball_is_lost() || edge_is_held() || holder_turns_away()) return true;
  if (cross_comes()) return false;
  if (nobody_waits()) return true;
  const int32_t by = t.holder;
  if (!is_player(by)) return false;
  if (off_up(moves) < 65.0f && std::fabs(turn(w.on_pitch(by).facing, direction(ball, own))) < 115.0f && (level_squared(own, way_end(me)) > 4.0f || speed > w.metres_at(22.5f) * 0.8f)) return false;
  return !ahead(up * pitch.penalty_area_x, ball.x, 0.0f) && off_up(w.moves_to(by)) >= 45.0f;
}
// 0x14098D200
bool BoxRun::nobody_waits() const {
  const float before_area = pitch.penalty_area_x - 8.0f;
  if (r.may_cross(man) && ball_along() > before_area) return false;
  const int32_t by = w.at_ball;
  if (is_player(by)) {
    const float facing = w.on_pitch(by).facing;
    if (off_up(facing) > 135.0f || std::fabs(turn(facing, direction(ball, own))) > 135.0f) return false;
  }
  const bool deep = is_player(by) && (up * r.line <= before_area || !ahead(ball.x, own.x, 7.0f));
  if (!deep && runs_offside(r, man, w.walker(me), 3, -4.0f)) return true;
  if (t.needs_goals || b.free_role[at(man)] || !r.beyond(man, -10.0f) || !ahead(ball.x, own.x, 0.0f)) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && r.on_pitch(n) && goes_in_too(n) && stage_of(n) == BoxStage::waits && !ahead(r.his(n).x, own.x, 0.0f)) return true;
  return false;
}

// Whoever gets the ball next is of this team, and has it soon.
bool BoxRun::receives_soon(float metres_squared, float seconds) const {
  return is_player(t.receiver) && t.receiver / kShapeMen == t.side && w.kept->squared[at(t.receiver)] <= metres_squared && static_cast<int32_t>(w.receiver_to_ball) <= w.frames(seconds);
}
// 0x14098B890
bool BoxRun::starts_past_marker() const {
  if (!is_player(t.holder) && !receives_soon(25.0f, 0.4f)) return false;
  if (r.cross_for(man) || r.through_for(man, true)) return false;
  if (pitch.penalty_area_x - 3.0f > along() || along() > pitch.goal_area_x - 2.0f || r.beyond(man, -2.0f) || !is_player(marker)) return false;
  const Vec3& his = marker_place();
  const float dz = his.z - own.z, to_ball = sign(ball.z - own.z);
  if (along() > up * his.x || std::fabs(dz) > 5.0f) return false;
  const float off_him = off_up(to_marker());
  if (off_him > 65.0f || (sign(dz) == to_ball && (std::fabs(dz) > 3.0f || off_him > 35.0f))) return false;
  if (sign(own.z) == sign(ball.z) && std::fabs(own.z) > pitch.goal.half_width) return false;
  const Vec3& end = way_end(me);
  const float off = off_up(direction(own, end));
  if ((off > 15.0f && sign(end.z - own.z) != to_ball) || off > 55.0f) return false;
  const float way = past_marker_way();
  if (r.guarded(me, way, 40.0f, 40.0f, false) || w.count_in_fan(t.side, own, way, 40.0f, 40.0f, 2.0f, false) != 0) return false;
  const Vec3 to = past_marker();
  if (std::fabs(to.z) > pitch.goal_area_half_width + 1.0f) return false;
  if (sign(to.z) == sign(ball.z) && std::fabs(to.z) > pitch.goal.half_width + 1.5f && off_up(direction(ball, own)) < 112.0f) return false;
  for (const int n : r.ordered(w.kept->goal(up).along)) {
    if (n == RunRules::kNone || n == man) break;
    const Vec3& mate = r.his(n);
    if (std::fabs(own.z - mate.z) <= 12.0f && std::fabs(mate.z - ball.z) <= std::fabs(own.z - ball.z)) return false;
  }
  return true;
}
// 0x14098AD10
bool BoxRun::starts_into_gap() {
  if (!is_player(t.holder) && !receives_soon(25.0f, 0.6f)) return false;
  if (r.cross_for(man) || r.through_for(man, true)) return false;
  if (pitch.penalty_area_x - 6.0f > along() || along() > pitch.penalty_mark_x + 2.0f || r.beyond(man, -0.3f) || !ahead(their_back, own.x, -7.0f) || !is_player(marker)) return false;
  const Vec3& his = marker_place();
  if (along() > up * his.x || std::fabs(his.z - own.z) > 4.0f) return false;
  if (ball_along() > pitch.penalty_mark_x && off_up(moves) < 78.0f && speed > per_frame(18.0f, t.rate)) return false;
  const std::optional<Vec3> found = gap(-sign(own.z), false);
  if (found) m.gap = *found;
  return found.has_value();
}
// 0x14098B100
bool BoxRun::starts_to_goal_line() const {
  const int32_t by = r.ball_man();
  if (!is_player(by) || (!is_player(t.holder) && w.kept->squared[at(by)] > 36.0f)) return false;
  if (r.cross_for(man) || r.through_for(man, true)) return false;
  const float line = pitch.goal_area_x, x = along();
  if (line - 2.0f > ball_along() || std::fabs(ball.z) > pitch.penalty_area_half_width + 2.0f) return false;
  const float turned = turn(up_way, w.on_pitch(by).facing);
  if (std::fabs(turned) > 95.0f || (std::fabs(turned) > 20.0f && sign(turn(up_way, w.kept->to_goal(by, up))) != sign(turned))) return false;
  if (std::fabs(own.z - ball.z) > 22.0f || std::fabs(own.z) > pitch.goal_area_half_width - 2.0f) return false;
  if ((line - 6.0f > x && (pitch.penalty_mark_x - 2.0f > x || std::fabs(own.x - ball.x) > 7.5f)) || x > line + 2.0f) return false;
  if (off_up(moves) < 35.0f && speed > per_frame(12.0f, t.rate)) return false;
  const Vec3& from = w.place(by);
  if (x > up * from.x || w.count_in_fan(t.side, own, up_way, 40.0f, 100.0f, 2.0f, true) != 0) return false;
  for (const int n : r.ordered(w.kept->goal(up).along)) {
    if (n == RunRules::kNone || n == man) break;
    if (std::fabs(own.z - r.his(n).z) <= 2.5f) return false;
  }
  // Somebody of the others has to be at the ball, or between it and him, and somebody able to cut off a pass.
  const auto& near = w.pitch->near[at(by)][at(1 - t.side)];
  const auto last = std::ranges::find_if(near, [](const Neighbour& q) { return !is_player(q.player); });
  const auto at_him = std::find_if(near.begin(), last, [&](const Neighbour& q) {
    const Vec3& his = w.place(q.player);
    return std::fabs(his.z) <= std::fabs(from.z) && (in_fan(his, from, up_way, 270.0f, 7.5f, 0.0f) || (std::fabs(his.z - from.z) <= 2.4f && std::fabs(his.x - from.x) <= 2.4f));
  });
  if (at_him != last) {
    if (up * w.place(at_him->player).x > up * from.x) return false;
  } else if (w.count_in_fan(1 - t.side, ball, direction(ball, own), 30.0f, level(own, ball), 2.0f, false) == 0) {
    return false;
  }
  for (int32_t q = (1 - t.side) * kShapeMen, end = q + kShapeMen; q < end; ++q)
    if (w.on_pitch(q).takes_part && cuts_way(ball, m.target, own, w.place(q), kShotSpeed, t.rate) >= 0.0f) return true;
  return false;
}
// He stops short while whoever looks after him runs on. 0x14098A830
bool BoxRun::starts_to_stop() const {
  if (r.way_lasts(man) < w.frames(0.2f) || r.cross_for(man) || r.through_for(man, true)) return false;
  const float mark = pitch.penalty_mark_x, fast = square(per_frame(15.0f, t.rate));
  const auto runs = [&](int32_t p) { return fast <= square(w.expected(p).z) + square(w.expected(p).x); };
  if (mark - 2.0f > along() || off_up(moves) > 65.0f || !runs(me) || !is_player(marker)) return false;
  const Vec3& his = marker_place();
  if (!in_fan(his, own, up_way, 50.0f, 10.0f, 0.0f) && !in_fan(his, own, up_way, 170.0f, 5.5f, 0.0f)) return false;
  if (r.guarded(me, w.home_way(), 80.0f, 3.5f, true)) return false;
  const float dz = his.z - own.z;
  if (sign(dz) != sign(ball.z - own.z) && std::fabs(dz) > 1.2f) return false;
  return (sign(own.z) != sign(ball.z) || std::fabs(own.z) <= 3.0f) && along() <= up * his.x && level_squared(own, ball) <= 324.0f && is_player(t.holder) &&
         ((mark <= along() && pitch.goal_area_half_width <= std::fabs(own.z)) || std::fabs(own.x - his.x) >= 1.0f) && runs(marker);
}
// The man with the ball cannot play it yet: he lets the others run past. 0x14098BF00
bool BoxRun::starts_to_stand() const {
  if (pace_now >= 3 || off_up(moves) > 88.0f || speed > per_frame(17.0f, t.rate) || pitch.penalty_area_x + 2.0f > along()) return false;
  const int32_t by = r.own_at_ball();
  if (!is_player(by)) return true;
  return r.frames_to_play(man, by) >= w.frames(0.8f) && (r.guarded(me, up_way, 60.0f, 7.0f, true) || r.guarded(me, up_way, 160.0f, 3.0f, true));
}

// Before he goes in. 0x140990EF0
void BoxRun::from_far() {
  const float x = ball_along(), edge = pitch.penalty_area_x;
  if (std::fabs(pitch.goal.line - own.x) < 9.0f || std::fabs(own.x) > pitch.goal.line) {
    if (!crosses_mate(m.stage)) return come_to(BoxStage::goes_in);
    come_to(BoxStage::crosses_mate);
  }
  if (const int mate = mate_at_post(); mate != RunRules::kNone && (m.post & ~2) == 0 && stage_of(mate) == BoxStage::crosses_mate) return come_to(BoxStage::goes_in);
  if (x <= edge && !r.ball_at_feet() && x <= along() && !r.can_cross_now()) return come_to(BoxStage::waits);
  if (cross_comes()) {
    if (!crosses_mate(m.stage)) return come_to(BoxStage::goes_in);
    come_to(BoxStage::crosses_mate);
  }
  if ((x < 14.0f && along() > x) || (m.post != CrossPost::edge && edge - 10.0f > x && along() > x)) return come_to(BoxStage::waits);
  if (m.stage == BoxStage::none) come_to(BoxStage::goes_in);
}

// 0x140990BF0
void BoxRun::after_dropping_back() {
  const float mark = pitch.penalty_mark_x;
  if (mark > along()) return come_to(BoxStage::goes_in);
  const int32_t by = w.at_ball;
  if (!is_player(by)) return;
  const RunMan& gives = r.s.men[at(by % kShapeMen)];
  if (w.walker(by).action == kLongKick || gives.last_order == kCrossWork || (gives.kicks_how == kWithHead && gives.next_action == kLongKick)) return come_to(BoxStage::goes_in);
  if (since() < w.frames(0.1f) && between(pitch.goal_area_x, mark, 50.0f) > along() && off_up(direction(ball, own)) > 85.0f && cross_comes()) return come_to(BoxStage::goes_in);
  if (since() >= w.frames(0.8f) && std::fabs(turn(w.place(by).z > 0.0f ? 180.0f : 0.0f, w.on_pitch(by).facing)) <= 125.0f && !can_drop_back(chosen_place(true))) come_to(BoxStage::goes_in);
}
// 0x14098F980
void BoxRun::after_line() {
  if (!r.beyond(man, -0.1f) || !ahead(ball.x, own.x, 0.5f)) return come_to(BoxStage::goes_in);
  if (faster_than_last()) return;
  const Vec3 to = chosen_place(true);
  int32_t pace = 4;
  hold_before_line(r, man, straight_way(own, to), pace);
  if (pace >= 2 && !r.beyond(man, 2.5f) && ahead(own.x, to.x, 0.0f)) come_to(BoxStage::goes_in);
}
// 0x140990120
void BoxRun::after_marker() {
  if (!is_player(marker) || marker != m.marker || along() > pitch.goal_area_x + 2.0f || way_left() < 1.0f || r.beyond(man, 0.5f)) return come_to(BoxStage::goes_in);
  if ((!young(0.5f) || m.stage_before != BoxStage::drops_back) && can_drop_back(m.target)) return come_to(BoxStage::drops_back);
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || !r.on_pitch(n) || (!r.runs(n) && !goes_in_too(n))) continue;
    const Vec3& his = r.his(n);
    if (ahead(own.x, his.x, -3.0f) && std::fabs(own.z - his.z) <= 4.5f && std::fabs(his.z - ball.z) <= std::fabs(own.z - ball.z)) return come_to(BoxStage::goes_in);
  }
}
// 0x14098FC40
void BoxRun::after_gap() {
  if (r.cross_for(man) || r.through_for(man, true) || short_pass_for_him()) return;
  const Vec3& end = way_end(me);
  if (along() > pitch.goal_area_x || way_left() < 1.0f || (way_left() < 3.0f && ball_along() > up * end.x && std::fabs(own.x - end.x) < 3.0f)) return come_to(BoxStage::goes_in);
  if (should_wait()) return come_to(BoxStage::waits);
  if (r.beyond(man, 0.5f)) return come_to(BoxStage::goes_in);
  if ((!young(0.5f) || m.stage_before != BoxStage::drops_back) && can_drop_back(m.target)) come_to(BoxStage::drops_back);
}
// 0x14098FF30
void BoxRun::after_goal_line() {
  if (along() > pitch.goal_area_x + 3.0f || r.beyond(man, 1.0f) || way_left() < 0.5f) return come_to(BoxStage::goes_in);
  if ((!young(0.5f) || m.stage_before != BoxStage::drops_back) && can_drop_back(m.target)) return come_to(BoxStage::drops_back);
  if (!young(0.5f) && starts_to_stand()) come_to(BoxStage::stands);
}
// 0x1409904D0
void BoxRun::while_going_in() {
  if (crosses_mate(m.stage)) come_to(BoxStage::crosses_mate);
  if ((!young(0.5f) || m.stage_before != BoxStage::drops_back) && can_drop_back(m.target)) return come_to(BoxStage::drops_back);
  const float fast = ramp_up(speed, w.metres_at(22.5f), w.metres_at(12.9f) * 0.8f), before = has_mate_at_post() ? 3.0f : off_up(moves) < 65.0f ? fast * 1.7f : 0.0f;
  const bool ready = pace_now <= 1 || along() > pitch.penalty_mark_x, settled = m.stage_before != BoxStage::along_line || !young(0.1f);
  if (ready && settled && !r.cross_for(man) && !r.through_for(man, true) && (ahead(r.line, own.x, before) || (ahead(r.line, own.x, 0.0f) && fast <= 0.0f))) return come_to(BoxStage::along_line);
  if (faster_than_last()) return come_to(BoxStage::along_line);
  if (ready && settled && !is_player(t.holder) && is_player(t.receiver) && w.receiver_to_ball > static_cast<float>(w.frames(0.2f)) && ahead(r.line, own.x, 0.3f)) return come_to(BoxStage::along_line);
  if (broke_away(0.8f)) return;
  if (m.turns_in == 0 && should_wait()) return come_to(BoxStage::waits);
  if (starts_past_marker()) return come_to(BoxStage::past_marker);
  if (starts_into_gap()) return come_to(BoxStage::into_gap);
  if (starts_to_goal_line()) return come_to(BoxStage::to_goal_line);
  if (starts_to_stop()) return come_to(BoxStage::stops);
  if (!young(0.5f) && starts_to_stand()) come_to(BoxStage::stands);
}

// 0x14098F780
void BoxRun::stages() {
  const int32_t before = m.stage;
  if (m.post == CrossPost::beside_goal) m.stage = BoxStage::as_told;
  switch (m.stage) {
    case BoxStage::none: case BoxStage::waits: from_far(); break;
    case BoxStage::comes_up: if (cross_comes()) come_to(BoxStage::goes_in); break;
    case BoxStage::crosses_mate: if (!crosses_mate(m.stage)) come_to(BoxStage::goes_in); break;
    case BoxStage::drops_back: after_dropping_back(); break;
    case BoxStage::stands: if (!young(0.3f)) come_to(BoxStage::goes_in); break;
    case BoxStage::along_line: after_line(); break;
    case BoxStage::as_told:
      if (m.post != CrossPost::beside_goal) m.chosen = 0, m.stage = BoxStage::none, from_far();
      break;
    case BoxStage::past_marker: after_marker(); break;
    case BoxStage::into_gap: after_gap(); break;
    case BoxStage::to_goal_line: after_goal_line(); break;
    case BoxStage::goes_in: while_going_in(); break;
    default: break;
  }
  if (m.stage == before) return;
  m.chosen = 0, m.began = now, m.stage_before = before, m.refused = 0;
  m.found = m.goes_past = m.goes_behind = false;
  m.marker = m.stage == BoxStage::past_marker ? marker : kNobodyInShape;
}

}  // namespace pes::match
