// A run into a free room: the order in which the places are looked for, and the ways beside the lanes.
#include "match/space_places.h"

#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/shape_turnover.h"
#include "match/team_tasks.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kShortPass = 1, kPlayed = 3;       // kinds of a touch (probable)
constexpr int32_t kBesideHolder = 2, kFarSide = 13;  // ManOrders::manner[0] of this run
}  // namespace

std::optional<Vec3> SpacePlaces::place_for(int man, const SpaceCandidates& who, const SpaceRunMemory& memory, int wanted, SpaceFound& found) const {
  const uint32_t bit = 1U << man;
  for (uint32_t* found_as : {&found.in_gap, &found.beside_holder, &found.beside_ball, &found.after_pass, &found.into_crowd}) *found_as &= ~bit;
  const int32_t reach = a.lane_reach[has_style_for_it(man)];
  const bool back = comes_back(man);
  Vec3 to{};
  if (just_ran(man) && lane_near(man, his(man), 70, 1, true, to)) return to;
  if (who.beside_holder == man) {
    found.comes_out = man, found.beside_holder |= bit;
    return beside_holder_place(man);
  }
  if (who.round_ball == man || who.past_line == man || who.before_goal == man) return to;
  const auto running = std::ranges::count(now, Run::chance, &ManOrders::task);
  if (running >= wanted) return best_lane(man, kFreeLane, true, found.ends, to) ? std::optional(to) : std::nullopt;
  if (who.past_wing == man) return past_wing_place(man);
  if (who.wing_play == man) {
    lane_near(man, {line, 0.0f, sign(ball.z) * 6.0f}, 0, 4, true, to);
    return to;
  }

  const bool pulls_away = task(man) == Run::pulls_away;
  if (pulls_away && pulls_to_goal(man, to)) return to;
  if (goes_on_after_pass(man, to)) {
    found.after_pass |= bit;
    return to;
  }
  if (!back && best_lane(man, reach, false, found.ends, to)) return to;
  if (pulls_away) return {};
  const auto as = [&](uint32_t& which, const Vec3& place) { which |= bit; return place; };
  if (runs_through_crowd(man)) return as(found.into_crowd, to);
  if (a.crowd.known) return may_call_again(memory) && goes_with_dribbler(man) ? std::optional(as(found.beside_holder, beside_holder_place(man))) : std::nullopt;
  if (past_marker_place(man, to)) {
    found.past_marker = man;
    return to;
  }
  if (gap_place(man, to)) return as(found.in_gap, to);
  if (may_call_again(memory) && (goes_outside(man) || goes_past_holder(man))) return as(found.beside_holder, beside_holder_place(man));
  if (std::fabs(ball.z) <= pitch.penalty_area_half_width ? across_ball(man, to) : across_wing(man, to)) return as(found.beside_ball, to);
  if (found.far_side == kNone && waits_far_side(man)) {
    found.far_side = man;
    return to;
  }
  if (found.plays_on == kNone && goes_on_play(man)) {
    found.plays_on = man;
    return to;
  }
  return {};
}

Vec3 SpacePlaces::beside_holder_place(int man) const {
  const int32_t by = t.holder;
  float z = is_player(by) ? later(by, 0.5f).z : ball.z;
  if (constexpr int32_t kOffers = 16; w.men[i(man)].kind == kOffers) {
    constexpr int32_t kSupports = 34;        // a task
    z = ball.z;
    for (int n = 0; n < kShapeMen; ++n)
      if (n != man && on_pitch(n) && w.men[i(n)].kind == kOffers && task(n) == kSupports) z = his(n).z;
  }
  return within({line, 0.0f, sign(z - his(man).z) * 12.0f + z}, pitch, 1.0f);
}
Vec3 SpacePlaces::past_wing_place(int man) const { return {their_line(), 0.0f, sign(ball.z - his(man).z) * 10.0f + ball.z}; }

bool SpacePlaces::pulls_to_goal(int man, Vec3& to) const {
  const int32_t me = mine(man), by = t.holder;
  if (task(man) != Run::pulls_away || way_lasts(man) < w.frames(0.3f) || !beyond(man, -2.5f)) return false;
  const Vec3& p = his(man);
  const float x = along(man), edge = pitch.penalty_area_x, to_goal = w.kept->to_goal(me, up);
  if (std::fabs(p.z) < 6.0f || edge - 12.0f > x || x > edge + 5.0f || apart(p, ball) < 4.0f || ball_up() > x || sign(ball.z - p.z) != sign(0.0f - p.z)) return false;
  if (off_up(direction(ball, p)) < 15.0f || off_up(to_goal) < 24.0f || !is_player(by) || w.pitch->distance_squared(me, by) > 324.0f) return false;
  if (std::fabs(turn(w.on_pitch(by).facing, wrapped_degrees(w.pitch->bearing[i(by)][i(me)]))) > 65.0f) return false;
  Vec3 end = p;
  go(end, wrapped_degrees(to_goal), 100.0f);
  const float x_line = line_at_pass(man);
  const std::optional<Vec3> meets = ways_cross(p, end, {x_line, 0.0f, 10000.0f}, {x_line, 0.0f, -10000.0f});
  if (!meets || crosses_holder(w, man, *meets, w.walker(me).pace, 0.0f) || is_taken(man, *meets, true, true)) return false;
  to = *meets;
  return true;
}

// He has played the ball forward and goes on past the man who gets it, if nobody else can do it from nearer.
bool SpacePlaces::goes_on_after_pass(int man, Vec3& to) const {
  const int32_t by = w.at_ball;
  if ((w.touch_kind != 1 && w.touch_kind != 2) || std::abs(m.frame - m.touch_frame) > w.frames(1.0f) || !is_player(t.holder) || off_up(direction(s.touch_place, ball)) > 28.0f || !is_player(by)) return false;
  if (!ahead(t.lines[i(1 - t.side)].back, ball.x, 0.0f)) return false;
  const Vec3 &at = w.place(by), &p = his(man);
  const auto beside = [&](const Vec3& q) { return std::fabs(at.z) <= std::fabs(q.z) && same_way(at, ball, q); };
  if (!beside(p) || !can_go_past(man, to)) return false;
  const float far = level_squared(p, ball);
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || !on_pitch(n) || !beside(his(n))) continue;
    if (Vec3 there{}; can_go_past(n, there) && far > level_squared(his(n), ball)) return false;
  }
  return true;
}
bool SpacePlaces::can_go_past(int man, Vec3& to) const { return past_mate(man, to) || past_mate_deep(man, to); }
Vec3 SpacePlaces::beside_mate(int man, const Vec3& at) const {
  const float off = std::fabs(at.z - his(man).z), past = off + 7.5f < 9.0f ? ((9.0f - off) - 7.5f) + 7.5f : 7.5f;
  Vec3 to{t.lines[i(1 - t.side)].back, 0.0f, sign(at.z - his(man).z) * past + at.z};
  if (apart(to, ball) > 11.0f) to.z = sign(to.z - ball.z) * 11.0f + ball.z;
  return to;
}
bool SpacePlaces::room_beside_mate(int man, const Vec3& to) const {
  const Vec3 &at = w.place(w.at_ball), &p = his(man);
  if (w.side_within(t.side, to, 8.0f, 0) > (in_fan(at, to, 0.0f, 360.0f, 8.0f, 0.0f) ? 1 : 0)) return false;
  const float way = direction(p, to), far = level(p, to) + 5.0f;
  return w.count_in_fan(t.side, p, way, 40.0f, far, 0.0f, true) <= (in_fan(at, p, way, 40.0f, far, 0.0f) ? 1 : 0);
}
bool SpacePlaces::past_mate(int man, Vec3& to) const {
  if (m.touched_by != mine(man) || along(man) > pitch.penalty_area_x - 2.0f || !is_player(w.at_ball)) return false;
  const Vec3 &p = his(man), &at = w.place(w.at_ball);
  if (apart(p, at) > 12.0f || std::fabs(p.x - at.x) > 18.0f || !ahead(p, at, 3.0f)) return false;
  if (!beyond(man, -20.0f) && !ahead(t.lines[i(1 - t.side)].back, p.x, -20.0f) && !ahead(t.lines[i(t.side)].front, p.x, -15.0f)) return false;
  if (beyond(man, -7.0f)) return false;
  const Vec3 there = beside_mate(man, at);
  return room_beside_mate(man, there) && lane_near(man, there, 95, 2, true, to);
}
bool SpacePlaces::past_mate_deep(int man, Vec3& to) const {
  const Vec3& p = his(man);
  const float half = pitch.goal_area_half_width;
  if (pitch.penalty_area_x - 10.0f > along(man) || half > std::fabs(p.z) || std::fabs(ball.z) > half + 4.0f || apart(p, ball) > 12.0f || ahead(ball, p, -6.0f) || level_squared(p, ball) > 324.0f || !is_player(w.at_ball)) return false;
  const Vec3 there = beside_mate(man, w.place(w.at_ball));
  return room_beside_mate(man, there) && lane_near(man, there, 95, 2, true, to);
}

// Past the man with the ball: it has not been done for a while, and nobody is about to.
bool SpacePlaces::may_call_again(const SpaceRunMemory& memory) const {
  if ((is_player(memory.called) && w.at_ball == memory.called) || std::abs(m.frame - memory.since) < w.frames(3.0f)) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && task(n) == Run::chance && manner(n, 0) == kBesideHolder) return false;
  return true;
}
bool SpacePlaces::goes_with_dribbler(int man) const {
  const int32_t by = t.holder;
  if (!is_player(by) || !had_ball(1.0f)) return false;
  const Vec3 then = later(by, 0.7f);
  if (along(man) > up * then.x || apart(his(man), then) > 8.0f || std::fabs(then.z) > pitch.penalty_area_half_width) return false;
  const float goes = direction(then, way_end(by)), now_off = turn(up_way, w.moves_to(by)), then_off = turn(up_way, goes);
  for (const float off : {std::fabs(now_off), std::fabs(then_off)})
    if (off < 5.0f || off > 120.0f) return false;
  if (std::fabs(turn(goes, w.on_pitch(by).facing)) > 55.0f) return false;
  const float side = side_of(w.pitch->bearing[i(by)][i(mine(man))]);
  return side == sign(now_off) && side == sign(then_off) && across(w.expected(by)) >= kmh(10.0f);
}
bool SpacePlaces::goes_outside(int man) const {
  constexpr int32_t kTaken = 2;              // a kind of the last touch (open)
  const Vec3& p = his(man);
  const int32_t by = w.at_ball;
  const float half = pitch.half_width, wing = pitch.penalty_area_half_width, goal_area = pitch.goal_area_half_width;
  if (!a.goes_outside || !beside_toucher(man) || w.touch_kind == kTaken || std::fabs(ball.z) > half - 7.5f || !beyond(man, -5.0f)) return false;
  const int last = rank(w.kept->goal(up).along, man);
  if (last == 0 || ahead(ball, p, 0.0f)) return false;
  const bool deep = ball_up() <= pitch.penalty_area_x - 18.0f && zone(ball) != 0;
  if (std::fabs(ball.z) < 13.0f || !ahead(their_line(), ball.x, deep ? -15.0f : -20.0f) || off_up(direction(p, ball)) < (deep ? 35.0f : 27.0f)) return false;
  int running = 0;
  for (int n = 0; n < kShapeMen; ++n) running += on_pitch(n) && runs(n);
  if (running >= 3 || role(man) <= Role::defensive_midfielder) return false;
  if (outermost_of_row(t, before, man, false) && std::fabs(before.places[i(man)].z - ball.z) > 12.0f && std::fabs(ball.z) < 15.0f) return false;
  if (deep && ((std::fabs(p.z) > wing && std::fabs(p.z) > std::fabs(ball.z)) || (last < 3 && ahead(t.lines[i(t.side)].front, ball.x, -10.0f)))) return false;
  if (ahead(w.place(by), p, -2.0f)) return false;
  const bool has_mate = rank(s.from_touch_line[ball.z > 0.0f ? 0 : 1], by % kShapeMen) != 0;
  if (apart(p, ball) > (has_mate ? 12.0f : 20.0f)) return false;
  const Vec3 to{ball.x, 0.0f, sign(ball.z - p.z) * 7.0f + ball.z};
  const float wide = std::fabs(to.z);
  if (wing > std::fabs(p.z) && w.count_in_fan(t.side, p, up_way, 80.0f, 20.0f, 3.0f, true) == 0 && beyond(man, -12.0f) && wide > std::fabs(p.z)) return false;
  const bool goes_wide = has_mate && wide > std::fabs(p.z) && wide > wing - 3.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || mine(n) == by || !on_pitch(n)) continue;
    const Vec3& q = his(n);
    const float far = std::fabs(q.z);
    if (same_half(to, q) && wide > wing && task(n) == Run::overlap) return false;
    if (goes_wide && same_half(to, q) && far > std::fabs(p.z) && apart(p, q) > 5.0f && far > wing && (std::fabs(p.x - q.x) < 8.0f || ahead(p, q, 0.0f))) return false;
    if (apart(to, q) < 5.5f && (std::fabs(ball.z) > goal_area || deep || std::fabs(q.x - ball.x) < 8.0f) && (beyond(n, -7.0f) || ahead(p, q, 8.0f))) return false;
    if (std::fabs(ball.z) > wing && same_half(ball, q) && far > std::fabs(ball.z) && !runs(n) && std::fabs(run_end(n).z) > wing) return false;
    if (level_squared(q, to) < 49.0f) return false;
    if (std::fabs(q.x - p.x) < 6.0f && same_half(p, q) && std::fabs(turn(direction(q, way_end(mine(n))), direction(q, to))) < 35.0f) return false;
  }
  return true;
}
bool SpacePlaces::goes_past_holder(int man) const {
  const Vec3& p = his(man);
  const float goal_area = pitch.goal_area_half_width, wing = pitch.penalty_area_half_width, edge = pitch.penalty_area_x, wide = std::fabs(ball.z), his_wide = std::fabs(p.z);
  if (sends_ball(w.walker(mine(man)).action) || ahead(ball, p, 1.0f) || !ahead(ball, p, -7.0f) || apart(p, ball) > 10.0f || (ahead(ball, p, 0.0f) && apart(p, ball) > 2.5f)) return false;
  if (off_up(w.moves_to(mine(man))) < 45.0f && across(w.expected(mine(man))) > w.metres_at(22.5f)) return false;
  const Role plays = plays_as(man);
  if (wide > goal_area + 3.0f && wide > his_wide && (can_cross_now() || plays == Role::centre_forward || apart(p, ball) > 5.0f || beyond(man, -6.5f))) return false;
  const Vec3 to = beside_holder_place(man);
  const int forwards = s.shape->row(Phase::attacking, ShapeRow::attack).men;
  if ((plays == Role::centre_forward || (plays == Role::second_striker && !(forwards > 1 && (forwards != 3 || outermost_of_row(t, *s.shape, man, false))))) && std::fabs(to.z) > 8.0f) return false;
  if (wide > pitch.half_width - 7.0f || ball_up() > edge || edge - 10.0f > ball_up() || level_squared(p, to) > 484.0f || level_squared(p, ball) > 144.0f) return false;
  if (!(along(man) <= edge && !beyond(man, -5.0f)) && goal_area > his_wide && std::fabs(to.z) > his_wide) return false;
  if ((goal_area + 3.0f > his_wide && !guarded(mine(man), up_way, 70.0f, 30.0f, false)) || is_taken(man, to, true, true)) return false;
  const bool goes_wide = std::fabs(to.z) > wing - 1.0f && std::fabs(to.z) > his_wide;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && n != man && mine(n) != w.at_ball && (level_squared(his(n), to) < 64.0f || (goes_wide && std::fabs(his(n).z) > wing && beyond(n, -12.0f)))) return false;
  const int lane = strip_of(pitch, to.z);
  for (int k = 1; k <= 3; ++k)
    if ((lane >= k && their_strip(lane - k) < kFreeLane) || (lane + k <= kStrips && their_strip(lane + k) < kFreeLane)) return false;
  return true;
}

bool SpacePlaces::linked(int play, int n, int other_man) const {
  const uint32_t both = 1U << n | 1U << other_man;
  return std::ranges::any_of(a.pairs[i(play)], [&](uint32_t group) { return (group & both) == both; });
}
bool SpacePlaces::plays_wide(int man) const {
  const bool creates = has_style(man, 1), either = has_style(man, 0) || creates;
  if (t.told(10, mine(man))) return false;
  if ((plays(6, man) && creates) || (plays(7, man) && either)) return true;
  if (!plays(3, man) || !either) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && on_pitch(n) && linked(3, man, n) && same_half(ball, his(n))) return true;
  return false;
}
bool SpacePlaces::waits_far_side(int man) const {
  const Vec3& p = his(man);
  const float wing = pitch.penalty_area_half_width, most = pitch.penalty_area_x - 12.0f;
  if (!plays_wide(man) || wing > std::fabs(ball.z) || std::fabs(p.z) > wing || !same_half(p, ball) || !ahead(ball, p, 8.0f) || along(man) > most || apart(ball, p) > 24.0f || ball_up() > most) return false;
  if (!others_in_fan(ball, up_way, 60.0f, 100.0f, 0.0f, false) && !others_in_fan(ball, up_way, 90.0f, 10.0f, 0.0f, false)) return false;
  const int32_t by = own_at_ball();
  if (!is_player(by)) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && n != man && mine(n) != by && ((task(n) == Run::chance && manner(n, 0) == kFarSide) || in_fan(his(n), ball, up_way, 70.0f, 50.0f, 0.0f))) return false;
  return w.side_within(t.side, {their_line(), 0.0f, sign(ball.z) * pitch.half_width}, 9.0f, 0, 1U << man | 1U << (by % kShapeMen)) == 0 && ball_at_feet();
}
bool SpacePlaces::goes_on_play(int man) const {
  const int32_t by = own_at_ball();
  if (!plays(8, man) || !has_style(man, 0) || !is_player(by) || !linked(8, man, by % kShapeMen) || !is_player(t.holder)) return false;
  if (ball_up() > pitch.penalty_area_x || std::fabs(ball.z) > pitch.penalty_area_half_width || !ahead(line, ball.x, -12.0f) || (w.touch_kind != kShortPass && w.touch_kind != kPlayed)) return false;
  return std::fabs(ball.x - s.touch_place.x) >= 12.0f && off_up(direction(s.touch_place, ball)) <= 45.0f;
}

}  // namespace pes::match
