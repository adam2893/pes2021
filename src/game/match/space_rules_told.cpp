// The rules for a run into a free room that come from what the team has ordered: its instructions and plays, the wishes of the man with the ball, and the place that each man has in the shape.
#include <algorithm>
#include <cstring>

#include "math/ramp.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/space_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn;

int32_t SpaceRules::manner(int man, int at) const {
  int32_t value = 0;
  std::memcpy(&value, (*s.before)[i(man)].manner.data() + at, sizeof value);
  return value;
}
bool SpaceRules::is_free_forward(int man) const {
  if (b.roams[i(man)]) return true;
  if (!has_style(man, 0)) return false;
  return !is_run(w.men[i(man)].last_run) || lasts(man, 2.5f);
}
bool SpaceRules::has_zone(int man) const {
  if (task(man) == Run::chance && manner(man, 4) != 0) return true;
  return t.instructions[3] == 1 || apart(his(man), before.places[i(man)]) < 10.0f || zone(ball) == 0;
}
bool SpaceRules::is_target_now(int man) const {
  if (has_style(man, 0) && plays(6, man)) return true;
  if (has_style(man, 1)) return false;
  return lone_forward(man) || (role(man) == Role::centre_forward && !t.told(5) && has_style(man, 2));
}

bool SpaceRules::wing_order(const SpaceTry& v, const SpaceFlags&) const {
  if (!t.told(7) && !(plays(1, v.man) && !leads(1, v.man))) return true;
  if (role(v.man) != Role::centre_forward) return true;
  if (pitch.goal.half_width > std::fabs(v.to.z)) return false;
  return ball_up() < 7.0f || pitch.goal_area_half_width > std::fabs(ball.z);
}
bool SpaceRules::wide_order(const SpaceTry& v, const SpaceFlags&) const {
  if (!t.told(5) || ball_up() > -5.0f || !ahead(ball, his(v.man), 18.0f)) return true;
  if (same_half(ball, v.to) && std::fabs(v.to.z) > pitch.half_width - 8.0f) return true;
  return pitch.penalty_area_half_width - 5.0f > std::fabs(ball.z) || !outermost_of_row(t, before, v.man, true);
}
bool SpaceRules::keeps_lane(const SpaceTry& v, const SpaceFlags&) const {
  return !t.told(10, mine(v.man)) || std::fabs(before.formation[0][i(v.man)].z - up * v.to.z) < 10.0f;
}
bool SpaceRules::settled_width(const SpaceTry& v, const SpaceFlags&) const {
  if (w.men[i(v.man)].kind != 14 || task(v.man) != Run::chance || lasts(v.man, 4.0f)) return true;
  const float aside = apart(ball, v.to);
  return aside >= 6.0f && aside <= 13.0f;
}
// Who runs to the edge of the area for a cross was to stay there unless he runs to a good place. The original reads the worth, a whole number,
// as if it were a real one: that is always next to nothing, and the rule never keeps anybody. The same in nobody_better().
bool SpaceRules::edge_is_enough(const SpaceTry&, const SpaceFlags&) const { return true; }
bool SpaceRules::keeps_near_ball(const SpaceTry& v, const SpaceFlags&) const {
  if (manner(v.man, 0) != 6 || lasts(v.man, 2.5f) || (lasts(v.man, 0.2f) && t.real_ball.y < 1.5f)) return true;
  return apart(ball, v.to) < 8.5f;
}
bool SpaceRules::play_six(const SpaceTry& v, const SpaceFlags&) const {
  if (pitch.penalty_area_half_width > std::fabs(v.to.z)) return true;
  if (!(plays(6, v.man) && has_style(v.man, 0)) && !(plays(7, v.man) && has_style(v.man, 9))) return true;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != v.man && on_pitch(n) && task(n) == Run::chance && s.men[i(n)].stage == 20 && same_half(way_end(mine(n)), v.to)) return false;
  return true;
}
bool SpaceRules::play_two(const SpaceTry& v, const SpaceFlags&) const {
  if (plays(2, v.man)) {
    if (leads(2, v.man)) return true;
  } else if (!plays(6, v.man) || !has_style(v.man, 1)) {
    return true;
  }
  if (role(v.man) != Role::centre_forward && (role(v.man) != Role::second_striker || std::fabs(before.formation[0][i(v.man)].z) > pitch.penalty_area_half_width)) return true;
  return pitch.goal_area_half_width + 5.0f > std::fabs(v.to.z);
}
bool SpaceRules::needed_before_goal(const SpaceTry& v, const SpaceFlags&) const {
  if (!a.needs_goals || (mine(v.man) != before.sent_forward && mine(v.man) != before.best_target)) return true;
  const Vec3& p = his(v.man);
  if (pitch.goal_area_half_width > std::fabs(p.z) && off_up(v.way) < 10.0f) return true;
  if (!same_way(p, ball, v.to)) return pitch.goal_area_half_width > std::fabs(v.to.z);
  const std::optional<Vec3> there = reaches_goal_area(v);
  return there && pitch.goal_area_half_width > std::fabs(there->z);
}
std::optional<Vec3> SpaceRules::reaches_goal_area(const SpaceTry& v) const {
  Vec3 far = his(v.man);
  go(far, math::wrapped_degrees(v.way), 300.0f);
  return crossing(his(v.man), far, {up * pitch.goal_area_x, 0.0f, 100.0f}, {up * pitch.goal_area_x, 0.0f, -100.0f});
}
bool SpaceRules::stays_wide(const SpaceTry& v, const SpaceFlags& f) const {
  if (f.from_outside || t.instructions[2] != 0 || !outermost_of_row(t, before, v.man, false) || role(v.man) == Role::centre_forward || has_style(v.man, 6)) return true;
  if (std::fabs(before.formation[0][i(v.man)].z) < 15.0f) return true;
  const Vec3& p = his(v.man);
  const float wide = std::fabs(p.z), aside = apart(p, ball);
  if (pitch.penalty_area_half_width > wide && (pitch.penalty_area_half_width - 2.0f > std::fabs(before.places[i(v.man)].z) || aside < 10.0f)) return true;
  if (std::fabs(v.to.z) > wide || apart(p, v.to) < 3.0f || off_up(v.way) < 22.0f) return true;
  return !(wide > std::fabs(ball.z) && aside < 12.0f) && zone(v.to) == 0;
}
bool SpaceRules::sent_inside(const SpaceTry& v, const SpaceFlags&) const {
  if (mine(v.man) != before.sent_forward && !roams_in_front(v.man) && !has_style(v.man, 2) && !has_style(v.man, 3)) return true;
  if (pitch.goal_area_half_width + 2.5f > std::fabs(v.to.z) || along(v.man) > pitch.goal_area_x) return true;
  const std::optional<Vec3> there = reaches_goal_area(v);
  return there && pitch.goal_area_half_width + 4.0f > std::fabs(there->z);
}
bool SpaceRules::target_in_middle(const SpaceTry& v, const SpaceFlags&) const {
  if (!is_target_now(v.man) || pitch.penalty_area_half_width - 5.0f > std::fabs(v.to.z) || std::fabs(his(v.man).z) > std::fabs(v.to.z)) return true;
  return off_up(v.way) < 15.0f;
}
bool SpaceRules::target_turns_out(const SpaceTry& v, const SpaceFlags&) const {
  if (!is_target_now(v.man)) return true;
  const Vec3& p = his(v.man);
  if (pitch.penalty_area_half_width - 5.0f > std::fabs(v.to.z) || pitch.penalty_area_x - 20.0f > ball_up() || pitch.penalty_area_half_width > std::fabs(ball.z)) return true;
  if (!same_half(p, ball) || std::fabs(p.z) > std::fabs(ball.z) || off_up(v.way) < 15.0f) return true;
  return others_in_fan(ball, up_way, 32.0f, 100.0f, 0.0f, true);
}
bool SpaceRules::striker_slows(const SpaceTry& v, const SpaceFlags& f) const {
  const Role plays_as = role(v.man);
  if ((plays_as != Role::defensive_midfielder && plays_as != Role::centre_midfielder && plays_as != Role::attacking_midfielder) || has_style(v.man, 9)) return true;
  if (v.from_ball < 196.0f || v.from_me < 64.0f || (v.from_ball < 324.0f && !f.shut)) return true;
  if (ahead(their_line(), ball.x, -13.0f) || ball_up() > pitch.penalty_area_x - 5.0f || ahead(their_line(), his(v.man).x, -7.0f) || v.me_ball > 169.0f) return true;
  if (!is_player(w.at_ball)) return true;
  const auto& near = w.pitch->near[i(w.at_ball)][i(t.side)];
  if (std::ranges::find(near, mine(v.man), &Neighbour::player) - near.begin() > 1) return true;
  if (pitch.penalty_area_x - 5.5f > along(v.man)) return false;
  return off_up(w.moves_to(mine(v.man))) <= 40.0f && kmh(15.0f) <= across(w.expected(mine(v.man))) && off_up(w.on_pitch(mine(v.man)).facing) <= 45.0f;
}
bool SpaceRules::wish_near(const SpaceTry& v, const SpaceFlags&) const {
  if ((wish(2) > 0 && v.from_ball < 576.0f) || v.from_ball < 289.0f || v.me_ball < 64.0f) return true;
  return pitch.penalty_area_x - 3.0f > along(v.man) || !ahead(ball, his(v.man), 8.0f) || off_up(v.ball_way) > 42.0f;
}
bool SpaceRules::reach_by_wish(const SpaceTry& v, const SpaceFlags& f) const {
  if ((t.instructions[1] != 1 && zone(ball) != 0) || wish(2) > 0) return true;
  const Vec3& p = his(v.man);
  const float to_him = direction(ball, p), x = along(v.man);
  if (x > pitch.penalty_area_x - 2.0f && v.from_ball > 324.0f && off_up(v.ball_way) < 22.0f && off_up(to_him) < 22.0f) return false;
  if (is_free_forward(v.man)) return true;
  if ((off_up(to_him) > 75.0f || std::fabs(p.z) > pitch.penalty_area_half_width - 7.0f) && x > pitch.penalty_area_x - 14.0f && apart(p, ball) > 20.0f && ahead(ball, p, -7.0f)) return true;
  if (wide_forward(v.man) && v.from_ball < 1600.0f && v.me_ball < 1600.0f && std::fabs(p.x - ball.x) < 20.0f) return true;
  if (t.told(1) && std::fabs(p.z) > pitch.penalty_area_half_width && v.from_ball < 2025.0f) return true;
  if (f.goes && v.from_ball < 2809.0f) return true;
  if (!f.contested) {
    if (v.from_ball < 1600.0f) return true;
    const int32_t me = mine(v.man);
    if (x <= pitch.penalty_area_x - 18.0f && !beyond(v.man, -6.0f) && off_up(v.way) >= 30.0f && is_player(t.holder) && off_up(w.pitch->bearing[i(t.holder)][i(me)]) >= 20.0f && !opponents_near(me, 4.0f) &&
        !guarded(me, up_way, 140.0f, 7.0f, true) && !guarded(me, v.way, 80.0f, 100.0f, false) && std::fabs(turn(w.on_pitch(me).facing, v.ball_way)) <= 75.0f)
      return true;
  }
  const float aside = apart(v.to, ball);
  if (ahead(line, ball.x, -8.0f) && aside < 30.0f) return true;
  if (x <= pitch.penalty_area_x - 10.0f && ball_up() <= pitch.penalty_area_x - 13.0f && std::fabs(p.x - ball.x) <= 7.0f && aside <= 36.0f) return true;
  const float more = f.from_outside ? 16.0f : 0.0f;
  if (v.from_ball > square(more + 24.0f)) return false;
  const float reach = std::clamp(ramp_up(ball_up(), 3.0f, pitch.penalty_area_x - 10.0f) * 10.0f + 22.0f + more, 0.0f, 42.0f);
  return (v.me_ball <= reach * reach && v.from_me <= 225.0f) || v.from_ball <= reach * reach;
}
bool SpaceRules::reach_by_line(const SpaceTry& v, const SpaceFlags& f) const {
  if ((t.instructions[1] != 1 && zone(ball) != 0) || wish(2) > 0 || f.goes || !f.contested || ball_up() > 5.0f) return true;
  const Vec3& p = his(v.man);
  const bool before_ball = off_up(direction(ball, p)) < 45.0f;
  if (!before_ball && ((rank(w.kept->goal(up).along, v.man) < 2 && ball_up() > -10.0f) || ahead(their_line(), ball.x, -5.0f))) return true;
  const float near = std::max(ramp_down(std::fabs(their_line() - ball.x), 5.0f, 12.0f), ramp_up(ball_up(), -5.0f, 5.0f));
  float reach = near * 8.0f + 15.0f + (f.from_outside ? 19.0f : 0.0f);
  if (has_clear_pass(v)) reach = std::max(reach, 26.0f);
  if (plays(5, v.man) && !leads(5, v.man)) reach = std::max(reach, 35.0f);
  if (has_style(v.man, 0)) reach = std::max(reach, 25.0f);
  return reach * reach > v.from_ball;
}
bool SpaceRules::has_clear_pass(const SpaceTry& v) const {
  const int32_t me = mine(v.man), by = w.at_ball;
  if (std::fabs(his(v.man).z) > pitch.penalty_area_half_width || along(v.man) > pitch.penalty_area_x - 14.0f || beyond(v.man, -6.0f) || !is_player(by)) return false;
  return v.from_ball <= 900.0f && w.kept->squared[i(by)] <= 64.0f && std::fabs(turn(v.ball_way, w.on_pitch(by).facing)) <= 110.0f && !guarded(me, up_way, 100.0f, 35.0f, false) &&
         !guarded(by, v.ball_way, 70.0f, 7.5f, true) && !guarded(me, up_way, 160.0f, 6.0f, true);
}
bool SpaceRules::leaves_crowd(const SpaceTry& v, const SpaceFlags&) const {
  return !(a.crowd.known && (a.crowd.men >> v.man & 1U) != 0 && ball_up() >= 17.0f && std::fabs(ball.z) <= 15.0f && pitch.goal_area_half_width <= std::fabs(v.to.z) &&
           (v.to.z > a.crowd.from + 10.0f || a.crowd.to - 10.0f > v.to.z));
}
bool SpaceRules::wing_wishes(const SpaceTry& v, const SpaceFlags& f) const {
  if (wish(1) > 0 || wish(2) > 0) return true;
  const int32_t by = t.holder;
  if (pitch.penalty_area_half_width > std::fabs(ball.z) && ball_up() > pitch.penalty_area_x - 5.0f) return true;
  if (v.from_ball > 1024.0f || !had_ball(3.0f) || !is_player(by) || std::fabs(turn(w.on_pitch(by).facing, v.beyond_way)) > 75.0f || guarded(by, v.beyond_way, 120.0f, 7.0f, true)) {
    if (v.from_ball > 529.0f && f.contested) return false;
    if ((ahead(ball, his(v.man), 10.0f) || apart(his(v.man), v.to) > 20.0f) && v.from_ball > 729.0f) return false;
  }
  return true;
}
bool SpaceRules::far_wishes(const SpaceTry& v, const SpaceFlags&) const {
  if (wish(0) <= 0 || wish(1) > 0 || wish(2) > 0 || pitch.penalty_area_half_width + 2.0f > std::fabs(ball.z) || pitch.penalty_area_x - 8.0f > ball_up() || !same_half(v.to, ball)) return true;
  return pitch.goal_area_half_width > std::fabs(v.to.z);
}

}  // namespace pes::match
