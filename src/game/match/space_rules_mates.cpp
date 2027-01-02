// The rules for a run into a free room that look at his own team: nobody runs where somebody else runs already, and who is in the better place goes first.
#include <algorithm>

#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/space_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::turn;

int SpaceRules::runs_now() const {
  int count = 0;
  for (int n = 0; n < kShapeMen; ++n) count += on_pitch(n) && runs(n) && task(n) != Run::overlap && !beyond(n, 1.0f) && way_lasts(n) <= 4 * w.frames(1.0f);
  return count;
}
// One of the two in the middle of the front row who leaves the other before him.
bool SpaceRules::outermost_forward(int32_t player) const {
  constexpr auto kFront = static_cast<int32_t>(ShapeRow::attack);
  const int man = player % kShapeMen;
  const Seat& seat = before.seats[1][i(man)];
  if (!t.told(2) || seat.row != kFront) return false;
  const int32_t men = before.rows[1][kFront].men, half = men >> 1;
  if (men <= 1) return men == 1;
  if ((men & 1) != 0) return seat.from_left == half;
  const auto inner = [&](int n) { return before.seats[1][i(n)].from_left == half || before.seats[1][i(n)].from_left == half - 1; };
  if (!inner(man)) return false;
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || before.seats[1][i(n)].row != kFront || before.seats[1][i(n)].from_left == seat.from_left || !inner(n)) continue;
    const float his_x = before.formation[0][i(man)].x, other_x = before.formation[0][i(n)].x;
    return other_x > his_x || (other_x == his_x && seat.from_left == half);
  }
  return false;
}
bool SpaceRules::steps_out(int32_t player) const { return has_style(player % kShapeMen, 8) || has_style(player % kShapeMen, 11) || outermost_forward(player); }

bool SpaceRules::near_back_man(int man) const {
  if (!is_player(w.at_ball) || role(man) < Role::side_midfielder) return false;
  const auto& goal = w.kept->goal(up).along;
  const int first = rank(goal, man);
  if (first != 0 && !(first == 1 && rank(goal, w.at_ball % kShapeMen) == 0)) return false;
  return apart(his(man), ball) <= 36.0f && along(man) <= pitch.penalty_area_x - 12.0f && beyond(man, -18.0f);
}

bool SpaceRules::keeps_from_runs(const SpaceTry& v, const SpaceFlags&) const {
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = mine(n);
    if (!on_pitch(n) || n == v.man || q == w.at_ball || q == s.sent_to_goal) continue;
    if (is_run(w.men[i(n)].last_run) && way_lasts(n) <= 2 * w.frames(1.0f) && apart(his(v.man), his(n)) <= 4.0f && level_squared(v.to, his(n)) <= 16.0f) return false;
  }
  return true;
}
bool SpaceRules::keeps_from_ends(const SpaceTry& v, const SpaceFlags&) const {
  for (const Neighbour& near : w.pitch->near[i(mine(v.man))][i(t.side)]) {
    const int32_t q = near.player;
    if (!is_player(q) || !w.on_pitch(q).takes_part || q == mine(v.man) || q == s.sent_to_goal) continue;
    const int n = q % kShapeMen;
    if (!is_run(task(n)) || lasts(n, 3.0f)) continue;
    if (near.distance_squared > 56.25f) return true;
    if (level_squared(v.to, run_end(n)) <= 49.0f) return false;
  }
  return true;
}
bool SpaceRules::one_on_wing(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (pitch.penalty_area_half_width - 4.0f > std::fabs(ball.z) || (pitch.penalty_area_half_width > std::fabs(ball.z) && v.me_ball < 144.0f) || along(v.man) < 15.0f) return true;
  if (!same_half(v.to, ball) || std::fabs(p.z) < 2.0f) return true;
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == v.man || !on_pitch(n) || !is_run(task(n))) continue;
    const Vec3 end = run_end(n);
    if (!same_half(end, ball) || std::fabs(end.z) > pitch.penalty_area_half_width) continue;
    if (role(v.man) == Role::centre_forward || std::fabs(p.x - his(n).x) < 8.0f || !beyond(n, -8.0f)) return false;
  }
  return true;
}
bool SpaceRules::keeps_from_puller(const SpaceTry& v, const SpaceFlags&) const {
  for (int n = 0; n < kShapeMen; ++n)
    if (n != v.man && on_pitch(n) && task(n) == Run::pulls_away && apart(his(n), v.to) <= 7.5f) return false;
  return true;
}
bool SpaceRules::line_is_free(const SpaceTry& v, bool going) const {
  constexpr int32_t kLetsGo = 17;            // the number of one of the team's plays
  if (going && beyond(v.man, -7.5f)) return true;
  const float reach = square(level(his(v.man), v.to) + 5.5f);
  const bool helps = a.at_goal.known && mine(v.man) == a.at_goal.second;
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone) continue;
    if (n == v.man) return true;
    const int32_t q = mine(n);
    if (q == w.at_ball || (helps && q == a.at_goal.player) || steps_out(q) || (task(n) == Task::base && a.let_go[i(n)] && w.idea == kLetsGo)) continue;
    if (!beyond(n, -8.5f)) return true;
    const float far = level_squared(his(n), v.to);
    if (far <= 30.25f && far <= reach) return false;
  }
  return true;
}
bool SpaceRules::near_mates_place(const SpaceTry& v) const {
  const float far = level(his(v.man), v.to);
  const bool gone = beyond_now(v.man, -4.5f);
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = mine(n);
    if (!on_pitch(n) || n == v.man || q == w.at_ball || q == s.sent_to_goal || role(n) < Role::second_striker) continue;
    const Vec3& home = before.places[i(n)];
    const float there = level_squared(his(n), v.to);
    if (level_squared(home, his(n)) <= 64.0f && there <= square(far + 10.0f) && (!gone || there <= far * far || far >= 6.5f) && level_squared(home, v.to) < 64.0f) return true;
  }
  return false;
}
bool SpaceRules::wing_is_taken(const SpaceTry& v, const SpaceFlags&) const {
  if (task(v.man) == Run::chance && (manner(v.man, 4) == 2 || manner(v.man, 4) == 4)) return true;
  const Vec3& p = his(v.man);
  const float edge = edge_of_wing();
  if (edge > std::fabs(v.to.z) || std::fabs(turn(p.z <= 0.0f ? 180.0f : 0.0f, v.way)) > 65.0f) return true;
  if (apart(ball, v.to) < 8.0f && !ahead(ball, v.to, 10.0f)) return false;
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone || n == v.man) continue;
    const Vec3& q = his(n);
    if (std::fabs(q.z) < edge) continue;
    if (!ahead(their_line(), q.x, -14.0f)) break;
    if (!same_half(q, p) || std::fabs(p.z) > std::fabs(q.z)) continue;
    if (runs(n) || task(n) == Run::pulls_away) return false;
    if (off_up(w.moves_to(mine(n))) <= 65.0f && speed(mine(n)) >= w.metres_at(12.9f) * 0.7f) return false;
  }
  if (!ahead(up * pitch.penalty_area_x, v.to.x, -5.0f)) return true;
  if (!same_half(ball, v.to) && std::fabs(ball.z) > pitch.goal_area_half_width && apart(p, v.to) < 7.0f) return false;
  return !((std::fabs(turn(v.ball_way, v.way)) < 35.0f || std::fabs(p.z) > std::fabs(ball.z)) && edge > std::fabs(ball.z));
}
bool SpaceRules::ends_apart(const SpaceTry& v, const SpaceFlags&) const {
  if (zone(v.to) != 0) return true;
  const Vec3& p = his(v.man);
  const float aside = math::ramp_up(std::fabs(v.to.z), pitch.goal_area_half_width, pitch.penalty_area_half_width) * 4.0f + 4.0f, reach = square(level(p, v.to) + 8.0f);
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || n == v.man || mine(n) == s.sent_to_goal || !is_run(task(n)) || ahead(his(n), p, 2.0f)) continue;
    const Vec3 end = run_end(n);
    if (level_squared(his(n), end) <= reach && apart(end, v.to) <= aside) return false;
  }
  return true;
}
bool SpaceRules::sees_mates_first(const SpaceTry& v, const SpaceFlags& f) const {
  if (f.clear || wish(1) > 0 || wish(2) > 0) return true;
  const Vec3& p = his(v.man);
  if (!ahead(ball, p, 7.0f)) return true;
  const int32_t by = w.at_ball;
  if (is_player(by) && !f.same_side && v.from_ball < 225.0f && std::fabs(turn(w.on_pitch(by).facing, v.ball_way)) < 60.0f) return true;
  const float far = level_squared(ball, p);
  if (far < 72.25f || off_up(direction(ball, p)) > 55.0f) return true;
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone) break;
    if (n == v.man || mine(n) == by || runs(n)) continue;
    if (ball_up() > along(n)) break;
    if (in_fan(his(n), ball, up_way, 60.0f, 30.0f, 3.0f)) return true;
  }
  for (int k = 0; k < 5; ++k) {
    const Vec3 later = along_way(w.walker(mine(v.man)), p, w.frames(0.5f) + k * w.frames(0.5f), w.metres_at(22.5f), t.rate);
    if (level_squared(ball, later) <= far && (ahead(line, later.x, -13.0f) || pitch.penalty_area_x - 8.0f <= up * later.x) && off_up(direction(ball, later)) <= 55.0f &&
        w.side_within(1 - t.side, later, 5.0f, 0) == 0)
      return false;
  }
  return true;
}
bool SpaceRules::nobody_nearer(const SpaceTry& v, const SpaceFlags&) const {
  if (off_up(v.way) < 22.0f) return true;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && mine(n) != w.at_ball && n != v.man && std::fabs(turn(direction(his(n), v.to), v.way)) <= 40.0f && v.from_me > level_squared(his(n), v.to)) return false;
  return true;
}
bool SpaceRules::first_on_side(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (pitch.penalty_area_half_width - 6.0f > std::fabs(ball.z) || off_up(direction(p, v.to)) < 22.0f || std::fabs(v.to.z) > std::fabs(p.z) || !same_half(p, ball) || std::fabs(p.z) < 8.0f) return true;
  if (off_up(direction(ball, p)) > 30.0f || !ahead(ball, p, 4.0f) || apart(before.places[i(v.man)], v.to) < 5.0f) return true;
  if (apart(p, ball) > 7.0f && apart(p, v.to) > 3.0f && off_up(direction(ball, v.to)) < 14.0f && off_up(direction(p, v.to)) > 35.0f) return true;
  for (const int n : ordered(s.from_touch_line[ball.z > 0.0f ? 0 : 1])) {
    if (n == kNone || mine(n) == w.at_ball) continue;
    if (ahead(ball, his(n), 4.0f) && in_fan(his(n), ball, up_way, 60.0f, 100.0f, 0.0f)) return n != v.man;
  }
  return false;
}
bool SpaceRules::ways_part(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (off_up(v.way) < 45.0f || apart(p, v.to) < 2.0f) return true;
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone) return true;
    if (n == v.man || mine(n) == w.at_ball) continue;
    const Vec3& q = his(n);
    if (!ahead(p, q, -6.0f)) return true;
    if (!runs(n)) continue;
    const Vec3 end = run_end(n);
    if (apart(v.to, end) <= 16.0f && same_way(q, end, p) && sign(end.z - q.z) != sign(v.to.z - p.z) && (off_up(direction(q, end)) >= 45.0f || apart(v.to, end) <= 12.0f)) return false;
  }
  return true;
}
bool SpaceRules::outer_mate_first(const SpaceTry& v, const SpaceFlags&) const {
  if (pitch.penalty_area_half_width > std::fabs(v.to.z) || (role(v.man) >= Role::side_midfielder && outermost_of_row(t, before, v.man, false))) return true;
  const int32_t by = own_at_ball();
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone || n == v.man) return true;
    const Vec3& q = his(n);
    if (mine(n) == by || std::fabs(q.z) < pitch.penalty_area_half_width - 3.0f || !same_half(q, v.to) || apart(his(v.man), q) > 12.0f) continue;
    if (runs(n) || role(v.man) < role(n)) return false;
  }
  return true;
}
bool SpaceRules::wing_mate_first(const SpaceTry& v, const SpaceFlags&) const {
  if (pitch.penalty_area_half_width - 2.0f > std::fabs(v.to.z)) return true;
  const Vec3& p = his(v.man);
  const int32_t by = own_at_ball();
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone) return true;
    if (n == v.man || mine(n) == by) continue;
    const Vec3& q = his(n);
    if (!ahead(p, q, -8.0f)) return true;
    if (same_half(q, v.to) && runs(n) && std::fabs(q.z) >= pitch.penalty_area_half_width && std::fabs(way_end(mine(n)).z) >= pitch.penalty_area_half_width && !(apart(p, q) < 4.0f && ahead(q, p, 6.0f)))
      return false;
  }
  return true;
}
bool SpaceRules::middle_is_free(const SpaceTry& v, const SpaceFlags& f) const {
  if (v.from_ball < 324.0f || !f.same_side || ahead(their_line(), ball.x, -15.0f)) return true;
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == v.man || !runs(n)) continue;
    const Vec3 end = run_end(n);
    if (apart(v.to, end) <= 12.0f && std::fabs(end.z) <= pitch.goal_area_half_width + 3.0f) return false;
  }
  return true;
}
bool SpaceRules::crosses_mate(const SpaceTry& v) const {
  const Vec3& p = his(v.man);
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == v.man || !on_pitch(n) || !runs(n) || along(v.man) > along(n)) continue;
    const float to_side = sign(turn(up_way, w.pitch->bearing[i(mine(n))][i(mine(v.man))])) * 20.0f;
    Vec3 his_way = p, other = his(n);
    go(his_way, math::wrapped_degrees(v.way - to_side), 8.0f);
    go(other, math::wrapped_degrees(math::wrapped_degrees(direction(his(n), way_end(mine(n)))) + to_side), 8.0f);
    if (ways_cross(p, his_way, his(n), other)) return true;
  }
  return false;
}

}  // namespace pes::match
