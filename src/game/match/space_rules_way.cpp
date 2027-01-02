// The rules for a run into a free room that judge the way itself, and how it goes together with the run that he is on; and all of them together.
#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/space_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr uint32_t kOnHisWay = 1U << 1 | 1U << 16 | 1U << 21;       // stages of a run in which he runs (RunMan::stage)
}  // namespace

Vec3 SpaceRules::run_on(int man, const Vec3& from, const Vec3& to) const {
  const std::optional<Vec3> end = past_line(man, from, to, up_way, 10.0f);
  return end ? *end : on_from(man, to, -1.0f);
}
Vec3 SpaceRules::beyond_target(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  const float leads = ramp_up(level(ball, p), 15.0f, 40.0f) * 8.0f + 10.0f, far = level(p, to);
  Vec3 out = to;
  if (far > leads) return to;
  go(out, up_way, std::fabs(leads - far));
  if (up * out.x > pitch.goal_area_x) out.x = up * pitch.goal_area_x;
  return out;
}
SpaceTry SpaceRules::look(int man, const Vec3& to, int32_t worth) const {
  const Vec3& p = his(man);
  return {man, to, direction(p, to), direction(ball, to), direction(ball, beyond_target(man, to)), level_squared(p, to), level_squared(ball, to), level_squared(p, ball), worth};
}
bool SpaceRules::beyond_their_line(int32_t player, float metres) const {
  const int side = player / kShapeMen;
  return forming::ahead_of(t.lines[i(1 - side)].offside, w.place(player).x, metres, side == t.side ? up : -up);
}

bool SpaceRules::turns_gently(const SpaceTry& v, const SpaceFlags&) const {
  if ((*s.before)[i(v.man)].manner[22] != 0) return true;
  const Vec3 from = soon(v.man, 0.5f);
  return std::fabs(turn(direction(his(v.man), way_end(mine(v.man))), direction(from, run_on(v.man, from, v.to)))) < 22.0f;
}
bool SpaceRules::went_deep(int man) const {
  const Vec3 &p = his(man), &end = way_end(mine(man));
  if ((role(man) != Role::second_striker && role(man) != Role::centre_forward) || w.men[i(man)].second_support == 0 || !a.shown[i(man)]) return false;
  if (static_cast<uint32_t>(a.shown_frames[i(man)]) > static_cast<uint32_t>(w.frames(4.0f)) || ball_up() > pitch.penalty_area_x * 0.5f || !ahead(ball, p, 3.0f)) return false;
  return std::fabs(p.z) <= std::fabs(ball.z) && off_up(direction(p, end)) >= 125.0f && level_squared(p, end) >= 1.0f;
}
bool SpaceRules::keeps_run(const SpaceTry& v, const SpaceFlags&) const {
  if (s.men[i(v.man)].stage != 1) return false;
  const Vec3& p = his(v.man);
  const float goes = direction(p, way_end(mine(v.man))), then = direction(soon(v.man, 0.5f), v.to);
  if (side_of(goes) == side_of(then) && std::fabs(turn(goes, then)) < 40.0f) return true;
  if (!same_half(p, ball) || std::fabs(ball.z) <= std::fabs(p.z) || !beyond(v.man, -15.0f)) return false;
  if (pitch.goal.half_width + 2.0f <= std::fabs(v.to.z) && !same_half(ball, v.to)) return false;
  const float along_by = std::fabs(p.x - ball.x);
  const float near = along(v.man) <= ball_up() || along_by <= 7.0f ? 1.0f : along_by < 20.0f ? (along_by - 20.0f) / -13.0f : 0.0f;
  return near * 20.0f + 5.0f > apart(p, v.to);
}
// Somebody of the others stands on his way.
bool SpaceRules::way_is_free(const SpaceTry& v, const SpaceFlags& f) const {
  const Vec3& p = his(v.man);
  const float reach = level(p, v.to) + 1.5f;
  const bool has_ball = beside_toucher(v.man);
  int32_t left_out = kNone;                  // who looks after the man beside the goal
  if (a.at_goal.known && is_player(a.at_goal.player) && apart(v.to, a.at_goal.place) < 10.0f) left_out = follower(a.at_goal.player % kShapeMen);
  int men = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n);
    if (!w.on_pitch(q).takes_part || q == left_out) continue;
    const float far = level_squared(p, w.place(q));
    men += far <= reach * reach && std::fabs(turn(direction(p, w.place(q)), v.way)) <= 19.0f && (!has_ball || far >= 10.240001f);
  }
  if (men == 0 || ((f.behind_marker || f.again) && men <= 1) || safe_dribble(v, f, men) || deep_dribble(v, f)) return true;
  if (men > 1 && !f.many) return false;
  for (int n = 0; n < kShapeMen; ++n)        // the one who goes to the ball does not count
    if (w.on_pitch(other(n)).takes_part && t.others[i(n)].task == Task::to_ball) return in_fan(w.place(other(n)), p, v.way, 38.0f, reach, 0.0f);
  return false;
}
// With the ball out on the wing he does not go across to it, nor past it.
bool SpaceRules::leaves_cross(const SpaceTry& v, const SpaceFlags&) const {
  const float wide = std::fabs(v.to.z), aside = apart(v.to, ball);
  if (std::fabs(ball.z) <= pitch.penalty_area_half_width || !may_cross(v.man)) return true;
  if (wide > pitch.goal_area_half_width && aside < 12.0f && (std::fabs(ball.z) > std::fabs(his(v.man).z) || std::fabs(ball.z) > wide || aside < 3.5f)) return false;
  return side_of(v.way) == side_of(direction(his(v.man), ball)) || off_up(v.way) <= 22.0f;
}
bool SpaceRules::bends_at_line(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  Vec3 from = soon(v.man, 0.3f);
  if (!ahead(line, p.x, 0.0f) && ahead(line, from.x, 0.0f)) from.x = line;
  if (std::fabs(turn(direction(from, v.to), up_way)) < 75.0f || sign(v.to.z - ball.z) == sign(p.z - ball.z)) return true;
  const float aside = apart(p, v.to);
  return aside <= 8.0f && (aside < 5.0f || apart(v.to, ball) < 5.5f);
}
bool SpaceRules::strips_are_free(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  const float wrong_line = offside_line_now(w, true);      // the original takes the line for the other team here, a fault of it
  Vec3 from = soon(v.man, 0.3f);
  if (!ahead(wrong_line, p.x, 0.0f) && ahead(wrong_line, from.x, 0.0f)) from.x = wrong_line;
  if (std::fabs(turn(direction(from, v.to), up_way)) < 80.0f || same_way(p, v.to, ball)) return true;
  const bool to_ball = p.z <= v.to.z;
  const int first = strip_of(pitch, to_ball ? ball.z : p.z), last = strip_of(pitch, to_ball ? p.z : v.to.z);
  if (first == last) return true;
  uint8_t most = 0;
  for (int k = first; k <= last; ++k) {
    const uint8_t busy = a.their_strips[i(k)];
    if (most < busy) most = busy;
    else if (most > busy && busy < 50) return false;
  }
  return true;
}
bool SpaceRules::near_goal_line(const SpaceTry& v, const SpaceFlags&) const {
  const float aside = apart(ball, v.to);
  if (!ahead(up * pitch.penalty_area_x, ball.x, 0.0f) || std::fabs(ball.z) > pitch.goal_area_half_width + 3.0f || pitch.goal_area_half_width > std::fabs(v.to.z)) return true;
  if ((role(v.man) == Role::full_back || role(v.man) == Role::side_midfielder || role(v.man) == Role::winger) && aside < 17.0f) return true;
  return aside < 14.0f && (std::fabs(his(v.man).z) > edge_of_wing() || edge_of_wing() > std::fabs(v.to.z));
}
bool SpaceRules::before_goal(const SpaceTry& v, const SpaceFlags&) const {
  const float off = std::fabs(ball_up() - pitch.goal_area_x), aside = apart(v.to, ball);
  float near = 1.0f;
  if (pitch.goal_area_x > ball_up() && off > 0.0f) {
    if (off >= 5.0f) return true;
    near = (off - 5.0f) / -5.0f;
    if (near <= 0.0f) return true;
  }
  return aside > near * 4.0f + 5.0f || (pitch.goal.half_width > std::fabs(v.to.z) && aside > 4.0f);
}
bool SpaceRules::winger_goes_in(const SpaceTry& v, const SpaceFlags&) const {
  if ((!has_style(v.man, 5) && !has_style(v.man, 4) && !has_style(v.man, 6)) || wish(1) > 0 || plays(2, v.man) || pitch.penalty_area_half_width - 4.0f > std::fabs(v.to.z)) return true;
  const Vec3& p = his(v.man);
  const float x = along(v.man);
  if (x < 15.0f || (v.from_ball < 225.0f && v.me_ball < 144.0f && pitch.penalty_area_half_width > std::fabs(v.to.z))) return true;
  if (x > pitch.penalty_area_x - 10.0f || (off_up(v.way) > 32.0f && apart(p, v.to) > 3.0f)) return false;
  if (apart(p, ball) > 24.0f) return true;
  for (const int32_t q : ordered_others(w.kept->goal(up).along)) {
    if (!is_player(q)) return true;
    if (q == w.their_keeper) continue;
    const Vec3& at = w.place(q);
    if (!ahead(p, at, -1.5f)) return true;
    if (apart(at, v.to) < 7.0f || v.from_me > level_squared(at, v.to) || in_fan(at, p, v.way, 70.0f, 100.0f, 0.0f)) return false;
  }
  return true;
}
bool SpaceRules::faster_than_marker(const SpaceTry& v, const SpaceFlags& f) const {
  const int32_t me = mine(v.man), marker = follower(v.man);
  if (f.behind_marker || w.walker(me).pace <= 1 || w.walker(me).action == 3 || !is_player(marker)) return true;
  const Vec3 &p = his(v.man), &his_marker = w.place(marker), &end = way_end(me);
  const Vec3 from = soon(v.man, 0.5f), to = run_on(v.man, from, v.to);
  const float goes = direction(p, end), then = direction(from, to), to_marker = direction(p, his_marker), side = side_of(then);
  const Vec3 meets = beyond_target(v.man, v.to);
  if (frames_to(me, meets) >= frames_to(marker, meets) && apart(p, his_marker) <= 6.0f && side == side_of(to_marker) && ahead(p, his_marker, -2.4f)) return false;
  if (!f.shut && side == side_of(direction(p, ball)) && sign(v.to.z - ball.z) == sign(p.z - ball.z)) return true;
  if ((side_of(goes) != side ? 18.0f : 25.0f) > std::fabs(turn(goes, then)) || (apart(his_marker, p) < 1.5f && off_up(to_marker) < 12.0f)) return true;
  constexpr Vec3 kNone{0.0f, -1.0f, 0.0f};   // no foot on that way: the original goes on with this
  const auto cuts = [&](const Vec3& a_way, const Vec3& b_way, const Vec3& last) {
    const Vec3 foot = foot_on(a_way, b_way, his_marker).value_or(kNone);
    return level_squared(his_marker, ahead(his_marker, foot, 0.0f) ? foot : last);
  };
  const float later = cuts(from, to, v.to);
  return later > 42.25f || later > cuts(p, end, run_end(v.man));
}
bool SpaceRules::enters_behind(const SpaceTry& v) const {
  const int32_t me = mine(v.man);
  const Vec3& p = his(v.man);
  if (pitch.goal.half_width + 1.0f > std::fabs(v.to.z) || apart(p, ball) > 12.0f || !ahead(ball, p, -5.0f) || beyond(v.man, -1.8f) || pitch.penalty_area_x - 12.0f > along(v.man)) return false;
  return guarded(me, direction(p, run_end(v.man)), 70.0f, 20.0f, false, 1.0f) && !guarded(me, v.way, 44.0f, 20.0f, false, 2.0f) && !opponents_near(me, 3.0f);
}
bool SpaceRules::keeps_bend(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t me = mine(v.man);
  const Vec3& p = his(v.man);
  if (w.walker(me).pace <= 2 || w.walker(me).action == 3 || std::fabs(p.z) > pitch.goal_area_half_width + 3.0f || apart(p, v.to) < 5.0f || std::fabs(p.x - ball.x) > 6.5f || !beyond(v.man, -8.5f)) return true;
  const Vec3 from = soon(v.man, 0.5f);
  const float then = direction(from, run_on(v.man, from, v.to)), to_ball = direction(p, ball);
  if (side_of(then) == side_of(to_ball) && sign(v.to.z - ball.z) == sign(p.z - ball.z)) return true;
  const float off = off_up(direction(ball, p)), off_to = off_up(direction(ball, v.to));
  return std::fabs(turn(direction(p, way_end(me)), then)) < 32.0f || off < 55.0f || off > 125.0f || off_to < 55.0f || off_to > 125.0f || enters_behind(v);
}
bool SpaceRules::same_bend(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t by = w.at_ball;
  if (!is_player(by) || w.kept->squared[i(by)] > 144.0f || std::fabs(ball.z) > pitch.goal_area_half_width + 5.0f || !ahead(their_line(), ball.x, -18.0f)) return true;
  const Vec3 from = soon(v.man, 0.3f);
  const Vec3 &end = way_end(mine(v.man)), &p = his(v.man);
  const float goes = turn(up_way, direction(from, end));
  if (std::fabs(goes) < 5.0f || sign(goes) == sign(turn(up_way, direction(from, v.to))) || sign(end.z - from.z) == sign(v.to.z - ball.z)) return true;
  return !in_fan(p, ball, up_way, 90.0f, 14.0f, 0.0f) && (!ahead(ball, p, 0.0f) || apart(ball, p) > 6.0f);
}
bool SpaceRules::goes_wide(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (pitch.penalty_area_half_width > std::fabs(v.to.z) || off_up(v.ball_way) > 30.0f || pitch.penalty_area_half_width - 4.0f > std::fabs(ball.z) || !same_half(ball, v.to)) return true;
  if (v.me_ball <= 30.25f || (v.me_ball < 144.0f && beside_toucher(v.man)) || off_up(direction(ball, p)) > 30.0f) return true;
  if (apart(p, ball) > 7.0f && apart(p, v.to) > 3.0f && off_up(v.ball_way) < 14.0f && off_up(v.way) > 35.0f) return true;
  if (!rival_within(v.to, square(std::sqrt(v.from_me) + 4.0f))) return true;
  if ((std::fabs(p.z) > std::fabs(ball.z) && apart(p, ball) > 2.0f) || apart(p, v.to) < 4.0f || off_up(v.way) < 50.0f) return false;
  return same_way(p, ball, v.to) && std::fabs(p.z) <= pitch.half_width - 6.0f;
}
bool SpaceRules::deep_wing(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  return pitch.penalty_area_half_width > std::fabs(v.to.z) || pitch.penalty_area_x > ball_up() || std::fabs(p.z) > std::fabs(ball.z) + 5.0f || !same_half(p, ball) || std::fabs(p.z) > pitch.penalty_area_half_width ||
         v.me_ball < 64.0f;
}
bool SpaceRules::deep_side(const SpaceTry& v, const SpaceFlags&) const {
  return pitch.goal.half_width > std::fabs(v.to.z) || pitch.goal_area_x - 6.0f > ball_up() || pitch.goal.half_width > std::fabs(ball.z) || std::fabs(his(v.man).z) > std::fabs(ball.z) + 7.0f ||
         !same_half(v.to, ball) || std::fabs(ball.z) > std::fabs(v.to.z);
}
bool SpaceRules::deep_angle(const SpaceTry& v, const SpaceFlags&) const {
  const float from = pitch.penalty_area_x - 5.0f;
  if (from > ball_up()) return true;
  const float deep = ramp_up(ball_up(), from, pitch.goal_area_x);
  return between(pitch.goal_area_half_width + 5.0f, pitch.goal_area_half_width - 2.0f, deep * 100.0f) > std::fabs(v.to.z) || apart(ball, v.to) < 14.0f;
}
bool SpaceRules::past_ball_way(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (pitch.penalty_area_half_width > std::fabs(ball.z) || !same_half(ball, p) || apart(p, ball) > 25.0f) return true;
  const float to_him = direction(ball, p), to_goal = direction(ball, {up * pitch.goal.line, 0.0f, 0.0f});
  return off_up(to_him) > 65.0f || std::fabs(turn(to_him, to_goal)) > 22.0f || std::fabs(turn(to_goal, direction(p, run_on(v.man, p, v.to)))) > 22.0f;
}
bool SpaceRules::crosses_ball(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  const float aside = apart(p, v.to);
  if (aside < 3.0f || off_up(v.way) < 72.0f) return true;
  return apart(v.to, ball) < 3.0f && aside < 10.0f && apart(p, ball) > 3.0f && aside > apart(ball, v.to) && off_up(v.ball_way) < 35.0f;
}
bool SpaceRules::turns_little(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  const int32_t me = mine(v.man);
  if (apart(p, v.to) < 3.0f || off_up(v.way) < 50.0f || same_way(p, ball, v.to) || !guarded(me, v.way, 50.0f, std::sqrt(v.from_me) + 4.0f, false, 2.0f)) return true;
  return std::fabs(turn(v.way, w.on_pitch(me).facing)) < 35.0f;
}
bool SpaceRules::marker_allows(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t marker = follower(v.man), me = mine(v.man);
  if (task(v.man) != Run::pulls_away || !is_player(marker)) return true;
  const Vec3 &p = his(v.man), &q = w.place(marker);
  if (!same_way(p, ball, v.to) && apart(p, v.to) > 3.0f) return false;
  if (same_way(p, q, v.to) && apart(v.to, p) > apart(q, p)) return false;
  const float off = turn(up_way, v.way);
  return kmh_from(across(w.expected(me)), t.rate) <= 7.0f || std::fabs(off) <= 12.0f || sign(turn(up_way, w.moves_to(me))) == sign(off);
}
bool SpaceRules::across_goal(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t marker = follower(v.man), me = mine(v.man);
  const Vec3 &p = his(v.man), &end = way_end(me);
  if (pitch.penalty_mark_x > along(v.man) || std::fabs(p.z) > pitch.goal_area_half_width || pitch.penalty_mark_x > ball_up() || same_half(ball, v.to) || apart(ball, v.to) < 6.0f || same_way(p, v.to, ball)) return true;
  if (std::fabs(v.to.z) < 3.0f || !same_way(p, ball, end) || off_up(direction(p, end)) < 3.0f || !is_player(marker)) return true;
  const Vec3& q = w.place(marker);
  const Vec3 step = w.expected(me);
  return same_way(p, q, ball) || along(v.man) > up * q.x || square(kmh(8.0f)) > step.z * step.z + step.x * step.x;
}
bool SpaceRules::runs_home(int man) const {
  constexpr int32_t kGaitStarts = 2;
  const int32_t me = mine(man), action = w.walker(me).action;
  return (action == 2 || action == 3) && (off_up(w.moves_to(me)) < 135.0f || w.on_pitch(me).gait != kGaitStarts);
}
bool SpaceRules::new_way(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t me = mine(v.man), by = w.at_ball;
  const Walker& he = w.walker(me);
  const float goes = speed(me);
  if (!runs_home(v.man) && (w.metres_at(32.7f) * 1.2f > goes || (he.action == 3 && w.metres_at(22.5f) >= goes))) return true;
  const int32_t stage = s.men[i(v.man)].stage;
  if (stage < 0 || stage > 21 || (kOnHisWay >> stage & 1U) == 0 || !is_player(by)) return true;
  const float facing = w.on_pitch(by).facing;
  if ((std::fabs(turn(facing, v.ball_way)) > 120.0f && w.kept->squared[i(me)] > 225.0f) || (!is_player(t.holder) && w.at_ball_frames > static_cast<float>(w.frames(0.6f))) || he.way.count == 0) return true;
  const bool between_points = he.next < he.way.count - 1;
  const Vec3 &from = between_points ? he.way.point[i(he.next)] : his(v.man), &to = he.way.point[i(between_points ? he.next + 1 : he.next)];
  const float way = direction(from, to), then = direction(soon(v.man, 0.5f), v.to), off = std::fabs(turn(way, then));
  if (kmh(16.0f) <= goes && beyond(v.man, -3.0f) && off >= 35.0f && !guarded(me, way, 36.0f, 30.0f, true)) return false;
  if (side_of(way) == side_of(then) || off_up(way) < 3.0f || (off_up(way) < 10.0f && off_up(then) < 35.0f && off < 45.0f)) return true;
  if (std::fabs(turn(then, w.moves_to(me))) < 35.0f && std::fabs(turn(then, facing)) < 45.0f && std::fabs(turn(then, m.players[i(me)].wants_to)) < 45.0f) return true;
  return off < 35.0f;
}
bool SpaceRules::same_side_again(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t me = mine(v.man);
  if (!through_for(v.man, true) || w.metres_at(32.7f) * 0.8f > speed(me)) return true;
  const float off = turn(up_way, w.moves_to(me));
  return std::fabs(off) < 12.0f || sign(off) == side_of(direction(soon(v.man, 0.3f), v.to));
}

bool SpaceRules::past_marker(int man) const {
  const int32_t marker = follower(man), me = mine(man);
  if ((task(man) != Run::chance && task(man) != Run::counter) || static_cast<uint32_t>(way_lasts(man)) < static_cast<uint32_t>(w.frames(3.0f)) || !is_player(marker)) return false;
  if (!beyond(man, -7.0f) || beyond(man, 1.0f) || w.pitch->distance_squared(me, marker) > 14.44f || through_for(man, true)) return false;
  if (pitch.penalty_area_x - 4.0f <= along(man) && kmh(10.0f) <= across(w.expected(me)) && is_player(t.holder) && std::fabs(turn(w.on_pitch(t.holder).facing, w.pitch->bearing[i(t.holder)][i(me)])) <= 75.0f) return false;
  return level_with_marker(man) || inside_marker(man);
}
bool SpaceRules::level_with_marker(int man) const {
  const int32_t marker = follower(man), me = mine(man);
  const Vec3 &p = his(man), &q = w.place(marker);
  if ((!in_fan(q, p, up_way, 70.0f, 5.0f, 0.0f) && !in_fan(q, p, up_way, 44.0f, 8.0f, 0.0f)) || off_up(direction(p, way_end(me))) > 55.0f) return false;
  return std::fabs(speed(me) - speed(marker)) <= 8000.0f / (t.rate * 3600.0f) && std::fabs(p.x - q.x) >= 0.6f && off_up(direction(q, way_end(marker))) <= 65.0f;
}
bool SpaceRules::inside_marker(int man) const {
  const int32_t marker = follower(man), me = mine(man);
  const Vec3 &p = his(man), &q = w.place(marker), end = run_end(man);
  const float way = direction(p, end);
  if (!same_way(p, ball, end) || off_up(way) < 22.0f) return false;
  if (ball.z - q.z >= 0.0f) return false;    // the original compares with the side of the man from himself, which is always +z: probably a slip
  if (!same_way(p, ball, q) || !in_fan(q, p, way, 40.0f, 10.0f, 0.8f) || std::fabs(across(w.expected(me)) - across(w.expected(marker))) > kmh(8.0f)) return false;
  return off_up(direction(ball, q)) >= 28.0f && off_up(direction(p, q)) >= 35.0f;
}
bool SpaceRules::wide_forward(int man) const {
  const Vec3& p = his(man);
  const float x = along(man);
  if (!has_style(man, 5) || x < 0.0f || x > pitch.penalty_area_x - 5.0f || std::fabs(p.z) < 6.0f) return false;
  const bool to_goal = task(man) == Run::chance && side_of(direction(p, way_end(mine(man)))) == side_of(w.kept->to_goal(mine(man), up));
  return apart(ball, p) >= 20.0f + (to_goal ? -3.0f : 0.0f) && beyond(man, -12.0f) && ahead(ball, p, 2.0f);
}

bool SpaceRules::may_run(const SpaceTry& v, const SpaceLimits& limits, const SpaceFlags& given) const {
  SpaceFlags f = given;
  const bool going = is_going(v.man);
  const auto all = [&](std::initializer_list<Rule> rules) { return std::ranges::all_of(rules, [&](Rule rule) { return (this->*rule)(v, f); }); };
  using R = SpaceRules;
  if (off_up(v.way) > 90.0f || apart(ball, v.to) > 48.0f) return false;
  if (!all({&R::wing_order, &R::wide_order, &R::keeps_lane, &R::settled_width, &R::edge_is_enough}) || (!going && !from_deep(v, f)) || !keeps_near_ball(v, f)) return false;
  if (w.touch_kind == 3 && apart(ball, v.to) >= 7.5f) return false;
  f.open = f.clear || !others_in_fan(ball, v.ball_way, 100.0f, 5.5f, 0.0f, true);
  if (!f.open && v.from_ball > limits.far * limits.far) return false;
  if (near_holder(v.to) || !all({&R::keeps_from_runs, &R::keeps_from_ends, &R::one_on_wing, &R::keeps_from_puller}) || !line_is_free(v, going) || (going && !turns_gently(v, f))) return false;

  const bool chance = s.chance_to_attack == 2;
  f.goes = (f.quick && quick_call(v, f)) || f.sent;
  if (!chance || !has_zone(v.man) || went_deep(v.man) || t.told(6) || has_style(v.man, 3))
    if (!going && !wide_forward(v.man) && !f.from_outside && !f.goes && wish(1) <= 0 && wish(2) <= 0 && !worth_calling(v, f, limits)) return false;
  if (std::fabs(v.to.z) > pitch.penalty_area_half_width && near_mates_place(v)) return false;
  const bool near_touch = beside_toucher(v.man) && beyond(v.man, -6.5f) && v.from_me <= v.from_ball;
  if (!near_touch && !ball_gets_by(v, f)) return false;
  if (!all({&R::across_soon, &R::leaves_cross, &R::wing_is_taken})) return false;
  if (!(going && keeps_run(v, f)) && !f.again && !all({&R::across_is_short, &R::across_is_held})) return false;
  if ((!chance && !corner_is_free(v, f)) || !all({&R::dribbler_near, &R::ball_is_loose}) || (!going && !before_holder(v, f)) || !way_is_free(v, f)) return false;
  if (!near_touch && ((in_fan(v.to, ball, up_way, 60.0f, 7.0f, 0.0f) && !in_fan(his(v.man), ball, up_way, 60.0f, 7.0f, 0.0f)) || !beside_line(v, f))) return false;
  if (!f.again && !f.behind_marker && !all({&R::bends_at_line, &R::strips_are_free})) return false;
  if (!all({&R::near_goal_line, &R::stays_wide}) || (!near_touch && !all({&R::before_goal, &R::gap_at_ball, &R::clears_ball}))) return false;
  if (!all({&R::sent_inside, &R::winger_goes_in, &R::play_six, &R::play_two, &R::needed_before_goal}) || (!going && !all({&R::reach_by_wish, &R::reach_by_line}))) return false;

  if (!ends_apart(v, f) || (f.shut && !way_of_pass(v, f)) || (!going && !comes_first(v, f))) return false;
  const bool chooses = !going && !f.sent;    // nobody and nothing has sent him
  if (a.looks_twice && chooses && !comes_to_ball(v, f)) return false;
  if (!near_touch && ((chooses && !sees_mates_first(v, f)) || !away_from_ball(v, f))) return false;
  if (going) {
    if (!faster_than_marker(v, f) || (!f.again && !keeps_bend(v, f)) || !same_bend(v, f)) return false;
  } else if (!all({&R::goes_wide, &R::deep_wing, &R::deep_side, &R::deep_angle, &R::nobody_nearer, &R::past_ball_way, &R::first_on_side, &R::faces_pass, &R::pass_by_foot, &R::target_turns_out})) {
    return false;
  }
  if (!target_in_middle(v, f) || (!going && !chance && ((!f.sent && wish(2) <= 0 && !room_at_side(v, f)) || !pass_is_free(v, f))) || !ways_part(v, f)) return false;
  if ((!going && !all({&R::striker_slows, &R::wish_near, &R::in_time})) || !crosses_ball(v, f)) return false;
  if (!going && (!turns_little(v, f) || (!is_player(t.holder) && off_up(v.way) >= 65.0f && v.from_me >= 9.0f))) return false;
  if (!b.ways.at(v.beyond_way) || (!going && !all({&R::outer_mate_first, &R::wing_mate_first, &R::beats_others, &R::marker_allows})) || !all({&R::leaves_crowd, &R::middle_is_free})) return false;
  if (pitch.penalty_area_half_width <= std::fabs(v.to.z) && pitch.penalty_area_x - 5.0f <= along(v.man)) return false;
  if (!asked_way(v, f) || shuts_wing(v, true) || !(going ? across_goal(v, f) : nobody_better(v, f))) return false;
  if (crosses_holder(w, v.man, v.to, w.walker(mine(v.man)).pace, 0.0f) || is_taken(v.man, v.to, true, true) || meets_ball(v) || crosses_mate(v)) return false;
  if (going && !f.behind_marker && ((!f.again && !new_way(v, f)) || !same_side_again(v, f))) return false;
  return all({&R::wing_wishes, &R::far_wishes, &R::strong_foot});
}

}  // namespace pes::match
