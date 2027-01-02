// The rules for a run into a free room that ask about the pass: whether the man at the ball can and will play it there, and whether it gets there.
#include <algorithm>
#include <bit>
#include <cmath>

#include "math/ramp.h"
#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/shape_turnover.h"
#include "match/space_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr uint8_t kBusy = 100;               // WalkSight::strips
constexpr float kBallSpeed = 22.2222232818604f, kQuietBall = 18.0555572509766f;     // metres in a second: 80 and 65 km/h
}  // namespace

bool SpaceRules::rival_within(const Vec3& place, float squared) const {
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part && level_squared(w.place(other(n)), place) < squared) return true;
  return false;
}
bool SpaceRules::ball_man_is_free() const {
  const int32_t by = own_at_ball();
  if (!is_player(by) || opponents_near(by, 2.0f) || guarded(by, up_way, 70.0f, 7.0f, true)) return false;
  const Vec3& from = w.place(by);
  const float middle = from.x + up * 3.5f;
  for (int n = 0; n < kShapeMen; ++n) {
    const Vec3& q = w.place(other(n));
    if (w.on_pitch(other(n)).takes_part && std::fabs(q.x - middle) < 3.5f && apart(q, from) < 2.0f) return false;
  }
  return true;
}
// Somebody of the others stands on the ball's way up the pitch or to the place, and the man is before the ball.
bool SpaceRules::ball_is_shut_in(const SpaceTry& v, const SpaceFlags& f) const {
  if (ball_up() > pitch.penalty_area_x - 3.0f || !ahead(ball, his(v.man), -2.0f) || ahead(their_line(), ball.x, -4.0f) || v.from_me > v.from_ball) return false;
  if (f.same_side && off_up(v.beyond_way) < 22.0f) return false;
  return others_in_fan(ball, up_way, 70.0f, 7.5f, 0.0f, true) || others_in_fan(ball, v.ball_way, 70.0f, 7.5f, 0.0f, true);
}
// A short pass that comes at once: nobody disturbs who plays it, and he is there in time.
bool SpaceRules::short_and_soon(const SpaceTry& v, int32_t by) const {
  if (v.from_ball > 576.0f && v.me_ball > 400.0f && !same_half(ball, v.to)) return false;
  if (w.kept->squared[i(by)] > 20.25f || v.from_ball > 400.0f || (v.from_ball > 196.0f && (beyond(v.man, -1.0f) || off_up(v.beyond_way) < 35.0f))) return false;
  if (guarded(by, v.to.z > ball.z ? 0.0f : 180.0f, 80.0f, 4.0f, true)) return false;
  if (!is_player(t.holder) && std::abs(m.frame - m.touch_frame) < w.frames(0.4f)) return false;
  return frames_to(mine(v.man), v.to) >= frames_to_play(v.man, by);
}
// He runs to a good place already, and has his way free.
bool SpaceRules::runs_well(const SpaceTry& v) const {
  const Vec3& p = his(v.man);
  return v.worth > 70 && v.from_ball < 484.0f && (along(v.man) < 20.0f || (std::fabs(p.z) < 10.0f && apart(p, v.to) < 4.0f)) && !guarded(mine(v.man), v.way, 84.0f, 50.0f, false);
}

bool SpaceRules::from_deep(const SpaceTry& v, const SpaceFlags&) const {
  if (is_run(task(v.man)) && way_lasts(v.man) > 2 * w.frames(1.0f)) return true;
  if (pitch.penalty_area_half_width > std::fabs(v.to.z) || !beyond_now(v.man, -4.0f)) return true;
  const Vec3& p = his(v.man);
  const float off = off_up(direction(ball, p)), aside = apart(p, ball), s_wide = ramp_up(aside, 10.0f, 26.0f);
  if ((off > 65.0f - s_wide * 25.0f && aside > 10.0f) || (off > 65.0f && v.me_ball < 196.0f) || v.me_ball <= 30.25f) return true;
  if (off > 35.0f && aside > 10.0f && v.from_ball <= 576.0f && !beyond_now(v.man, -2.5f) && off_up(v.way) < 22.0f && !guarded(mine(v.man), up_way, 120.0f, 40.0f, false)) return true;
  if ((std::fabs(p.z) > std::fabs(ball.z) && aside > 2.0f) || apart(p, v.to) < 4.0f || off_up(direction(p, v.to)) < 50.0f || !same_way(p, ball, v.to)) return false;
  return std::fabs(p.z) <= pitch.half_width - 6.0f;
}
bool SpaceRules::near_holder(const Vec3& to) const { return is_player(t.holder) && level_squared(w.place(t.holder), to) < 20.25f; }

bool SpaceRules::quick_call(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t by = w.at_ball;
  if (!is_player(by)) return false;
  const Vec3& p = his(v.man);
  const float facing = w.on_pitch(by).facing, aside = apart(p, ball);
  if ((!ahead(ball, p, 0.0f) || aside >= 7.5f) && std::fabs(turn(facing, direction(w.place(by), p))) > 120.0f) return false;
  const float way = direction(ball, v.to), near = ramp_down(level(p, ball), 15.0f, 32.0f), off = std::fabs(turn(way, facing));
  if (off > near * 25.0f + 90.0f) return false;
  if (off > 25.0f && off_up(facing) > 20.0f && side_of(way) != side_of(facing) && aside > 24.0f) return false;
  return level_squared(ball, v.to) >= 144.0f && !beyond(v.man, 0.0f);
}
bool SpaceRules::has_rival(const SpaceTry& v, float metres) const { return rival_within(v.to, square(level(his(v.man), v.to) + metres)); }

bool SpaceRules::open_for_short(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  const int32_t me = mine(v.man), by = w.at_ball;
  if (!beyond(v.man, -8.0f) || !ahead(their_line(), ball.x, -12.0f) || (!ahead(ball, p, -8.0f) && !ahead(their_line(), ball.x, -8.0f))) return false;
  if (guarded(me, up_way, 180.0f, 7.5f, true) || guarded(me, up_way, 145.0f, 10.0f, true) || guarded(me, up_way, 120.0f, 100.0f, false)) return false;
  if (along(v.man) > pitch.penalty_area_x - 8.5f || level_squared(v.to, ball) > 1764.0f || !is_player(by)) return false;
  return std::fabs(turn(w.on_pitch(by).facing, direction(ball, v.to))) <= 155.0f && rank(w.kept->goal(up).along, v.man) <= 3;
}
bool SpaceRules::far_and_free(const SpaceTry& v, const SpaceFlags&) const {
  if (ball_up() < -5.0f || std::fabs(turn(v.ball_way, w.on_pitch(w.at_ball).facing)) > 60.0f) return false;
  if (v.from_ball > square(t.instructions[1] != 0 ? 35.0f : 45.0f)) {
    if (t.instructions[2] != 0 && !t.told(1)) return false;
    if (pitch.penalty_area_half_width > std::fabs(his(v.man).z) || v.from_ball > 2304.0f) return false;
  }
  if (opponents_near(mine(v.man), 10.0f) || !beyond(v.man, -18.0f)) return false;
  const int strip = strip_of(pitch, v.to.z);
  for (const int step : {1, 2})              // the original asks about a third one too, and does nothing with it
    for (const int next : {strip - step, strip + step})
      if (next >= 0 && next <= kStrips && a.their_strips[i(std::min(next, kStrips - 1))] < kBusy) return false;
  if (std::fabs(v.to.z) > pitch.penalty_area_half_width && !beyond(v.man, -11.0f) && !guarded(mine(v.man), v.way, 70.0f, 30.0f, true)) return true;
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part && level_squared(w.place(other(n)), v.to) <= v.from_me) return false;
  return true;
}
bool SpaceRules::past_near_man(const SpaceTry& v, const SpaceFlags&) const {
  const float x = along(v.man);
  if (beyond(v.man, -5.0f) || v.from_ball < 900.0f || x > pitch.penalty_area_x - 2.0f || pitch.penalty_area_x - 20.0f > x || !ahead(ball, his(v.man), 5.0f) || off_up(v.ball_way) < 32.0f) return false;
  const int32_t by = t.holder;
  if (!is_player(by) || std::fabs(turn(v.ball_way, w.on_pitch(by).facing)) > 65.0f) return false;
  if (w.pitch->near[i(by)][i(t.side)][0].player == mine(v.man)) return false;
  if (guarded(mine(v.man), v.way, 80.0f, 50.0f, false, 4.0f) || guarded(by, v.ball_way, 60.0f, 5.0f, true)) return false;
  return w.side_within(1 - t.side, v.to, 5.0f, 0) == 0;
}
bool SpaceRules::runs_with_ball(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t me = mine(v.man);
  if (!beyond(v.man, -10.0f) || v.from_ball > 196.0f || v.me_ball > 144.0f || w.walker(me).action != 2) return false;
  if (off_up(w.moves_to(me)) > 32.0f || off_up(w.on_pitch(me).facing) > 32.0f || kmh(17.0f) > across(w.expected(me)) || guarded(me, up_way, 50.0f, 20.0f, false)) return false;
  return ahead(ball, his(v.man), -3.0f);
}
bool SpaceRules::beside_toucher(int man) const {
  if (has_style(man, 17) || (w.touch_kind != 1 && w.touch_kind != 2) || m.touched_by != mine(man) || std::abs(m.frame - m.touch_frame) > w.frames(1.0f)) return false;
  const bool deep = zone(ball) != 0;
  if (up * t.own_lines().middle > ball_up() && deep) return false;
  return level_squared(his(man), ball) <= square(deep ? 14.0f : 18.0f);
}

bool SpaceRules::worth_calling(const SpaceTry& v, const SpaceFlags& f, const SpaceLimits& limits) const {
  const int32_t by = w.at_ball, me = mine(v.man);
  if (!is_player(by)) return false;
  if (a.at_goal.known && a.at_goal.second == me) return true;
  const int others = runs_now();
  const auto& goal = w.kept->goal(up);
  if (v.me_ball < 225.0f && zone(his(v.man)) == 0 && others < 3) {
    const Men nearest = ordered(goal.squared);
    const int first = nearest[0] != kNone && mine(nearest[0]) == by ? nearest[1] : nearest[0];
    if (first == v.man) return true;
  }
  if (open_for_short(v, f)) return true;
  const float facing = w.on_pitch(by).facing, goes = direction(w.place(by), way_end(by)), aside = std::fabs(turn(v.ball_way, facing));
  const bool free_kick = t.part != 1 && t.restart_detail == 2;
  bool watched = true;                       // somebody is before the man at the ball
  if (w.kept->squared[i(by)] < 16.0f && ahead(ball, his(v.man), 0.0f) && !guarded(by, up_way, 90.0f, 5.0f, true)) watched = guarded(by, up_way, 140.0f, 1.0f, true);
  const int place = rank(goal.along, v.man);
  bool far_free = false;
  if (w.walker(by).work != 0 && !near_back_man(v.man) && f.shut) {
    bool refuses = !free_kick;
    if (t.instructions[0] == 0 && static_cast<uint32_t>(w.play_frames) < static_cast<uint32_t>(w.frames(4.0f))) refuses = false;
    if (!(aside >= 75.0f && watched) && (t.instructions[1] == 1 ? 576.0f : 900.0f) > v.from_ball) refuses = false;
    if (t.instructions[1] == 0 && zone(ball) != 0 && (aside < 75.0f || !watched) && v.from_ball < 1764.0f && (place < 2 || beyond(v.man, -6.5f))) refuses = false;
    bool settled = others >= 3;
    if (!settled) {
      if (far_and_free(v, f)) refuses = false, far_free = true;
      if (past_near_man(v, f)) refuses = false;
      settled = !runs_with_ball(v, f);
    }
    if (settled && refuses) return false;
  }
  if (others <= limits.most && limits.reach * limits.reach > v.from_ball && (limits.width > aside || !watched)) return true;
  if (others < 3 && !guarded(me, v.way, 40.0f, level(his(v.man), v.to) + 5.0f, true) && !(aside >= 75.0f && std::fabs(turn(v.ball_way, goes)) >= 75.0f && watched) &&
      (v.me_ball < 900.0f || v.from_ball < 900.0f) && !has_rival(v, -1.5f))
    return true;
  const uint32_t up_front = beside_ball_line();
  const bool in_front = (up_front >> v.man & 1U) != 0, offensive = role(v.man) >= Role::centre_midfielder;
  if (std::popcount(up_front) < 4 && offensive) return true;
  if (others < 3 && offensive && in_front && v.me_ball < 676.0f && aside < 90.0f && place < 3) return true;
  if (far_free) {
    if (others >= 3) return false;
    if (in_front && (aside < 55.0f || std::fabs(turn(facing, direction(ball, his(v.man)))) < 55.0f)) return true;
  }
  return others < 3 && !f.same_side && v.me_ball <= 1444.0f && aside <= 90.0f && along(v.man) <= pitch.penalty_area_x - 18.0f && off_up(v.way) <= 30.0f && !guarded(me, v.way, 80.0f, 100.0f, false);
}
// The men beside the ball and little before the last but one line of the others; a bit for each. 0x140A4F230
uint32_t SpaceRules::beside_ball_line() const {
  const int side = a.first_has_ball ? 0 : 1;           // whichever team it is: for the team without the ball the original counts the men of the other one
  const float to = side == t.side ? up : -up;
  const auto& along = w.kept->goal(to).along;
  float last = 0.0f;
  std::array<int32_t, kShapeMen> against = ordered_others(along);
  if (side != t.side) {
    const Men own = ordered(along);
    std::ranges::transform(own, against.begin(), [&](int n) { return n == kNone ? kNone : mine(n); });
  }
  for (const int32_t q : against)
    if (is_player(q) && to * w.place(q).x <= (ball.x - to * 1.5f) * to) {
      last = w.place(q).x;
      break;
    }
  if (to * last <= (ball.x - to * 7.0f) * to) last = ball.x - to * 7.0f;
  uint32_t men = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = side * kShapeMen + n;
    const Vec3& p = w.place(q);
    if (!w.on_pitch(q).takes_part || q == ball_man()) continue;
    if ((p.x * to > (ball.x - to * 5.0f) * to || p.x * to > last * to) && p.x * to > (ball.x - to * 12.0f) * to && apart(p, ball) <= 52.0f) men |= 1U << n;
  }
  return men;
}

bool SpaceRules::ball_gets_by(const SpaceTry& v, const SpaceFlags&) const {
  if (v.from_ball > 36.0f) return true;
  if (v.me_ball < 12.25f || std::fabs(ball.x - v.to.x) < 3.0f) return false;
  return others_in_fan(ball, v.ball_way, 30.0f, std::sqrt(v.from_ball) + 10.0f, 0.0f, false) && ahead(ball, his(v.man), 0.0f);
}
bool SpaceRules::across_soon(const SpaceTry& v, const SpaceFlags& f) const {
  const Vec3& p = his(v.man);
  if (is_free_forward(v.man) || wish(2) > 0 || wish(1) > 0 || zone(p) != 0) return true;
  if (std::fabs(p.x - ball.x) < 8.0f || ahead(p, ball, 0.0f) || ball_man_is_free()) return true;
  const float off = off_up(v.way);
  if (apart(p, ball) < 8.0f && std::fabs(p.x - ball.x) < 10.0f && off > 50.0f) return true;
  if (off_up(direction(ball, p)) > 30.0f || (off > 50.0f && same_way(p, v.to, ball) && off_up(v.ball_way) < 28.0f) || v.me_ball > 400.0f) return true;
  if ((m.last_restart != 1 && t.restart_detail == 2 && !beyond_now(v.man, -5.0f)) || !beyond_now(v.man, -8.0f)) return true;
  const auto good = [&] {
    return !f.shut && same_way(p, ball, v.to) && std::fabs(v.to.z) > 10.0f && apart(p, v.to) > 2.5f && ahead(ball, p, 8.0f) && off > 28.0f && v.from_ball < 484.0f && !beyond_now(v.man, -4.5f) &&
           v.from_me > 16.0f && v.me_ball < 484.0f && v.me_ball > 81.0f && !guarded(mine(v.man), v.way, 44.0f, std::sqrt(v.from_me) + 5.0f, true) && !rival_within(v.to, v.from_me);
  };
  return good() || (std::fabs(turn(w.on_pitch(mine(v.man)).facing, v.way)) <= 100.0f && w.run_frames >= 2 * w.frames(1.0f));
}
// What the two rules for a way across the pitch have in common: he need not ask.
bool SpaceRules::across_allowed(const SpaceTry& v) const {
  const int deep = zone(his(v.man));
  const bool free = (deep != 0 ? 400.0f : 676.0f) > v.from_ball || (t.instructions[1] != 1 && deep != 0) || runs(v.man) || (deep == 0 && off_up(v.ball_way) > 70.0f);
  return free && apart(his(v.man), v.to) < 7.0f;
}
bool SpaceRules::across_is_short(const SpaceTry& v, const SpaceFlags& f) const {
  const Vec3& p = his(v.man);
  if (across_allowed(v) || sign(p.z - v.to.z) == sign(p.z - ball.z)) return true;
  const float goal_way = wrapped_degrees(w.kept->goal(up).from[i(mine(v.man))] + 180.0f), off = off_up(v.way), aside = apart(p, v.to);
  if (off_up(direction(p, ball)) < 115.0f && off > 60.0f && aside > 6.5f) return false;
  if (zone(p) == 0 && !f.open) {
    if ((!f.shut || v.me_ball < 100.0f) && aside < 4.0f) return true;
    if (std::fabs(p.z) < 15.0f && off > 45.0f && std::fabs(turn(v.way, goal_way)) > 45.0f)
      if (off > 65.0f || ahead(ball, p, -3.5f) || std::fabs(v.to.z) > pitch.goal_area_half_width || apart(v.to, ball) > 18.0f) return false;
  }
  for (int n = 0; n < kShapeMen; ++n) {
    const Vec3& q = w.place(other(n));
    if (w.on_pitch(other(n)).takes_part && level_squared(q, ball) <= 4.0f && std::fabs(turn(direction(ball, q), v.ball_way)) < 60.0f) return false;
  }
  if (const int32_t by = w.at_ball; is_player(by)) {
    const float facing = w.on_pitch(by).facing, from_ball = apart(ball, v.to);
    if (off_up(facing) < 60.0f && speed(by) > w.metres_at(22.5f) * 0.6f && (std::fabs(p.x - ball.x) < 7.0f || !ahead(ball, p, 0.0f)))
      if (from_ball < 14.0f || (from_ball < 20.0f && std::fabs(v.to.x) < 10.0f)) return true;
    if (std::fabs(turn(facing, v.ball_way)) > 90.0f) return false;
    if (!guarded(by, up_way, 110.0f, 7.0f, true) && (std::fabs(p.z) > pitch.penalty_area_half_width || v.from_ball < 784.0f || from_ball < 22.0f)) return true;
  }
  return off < 24.0f || apart(p, ball) < 10.0f || (aside < 6.5f && off < 65.0f) || aside < 4.0f;
}
bool SpaceRules::across_is_held(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (across_allowed(v) || pitch.penalty_area_half_width - 2.0f > std::fabs(ball.z) || apart(ball, p) > 18.0f || same_way(p, v.to, ball) || std::fabs(v.to.z) > std::fabs(ball.z)) return true;
  if (off_up(direction(p, v.to)) < 22.0f || off_up(v.ball_way) > 70.0f || !ahead(ball, p, 8.5f)) return true;
  return apart(before.places[i(v.man)], v.to) < 8.5f || v.from_ball < 324.0f;
}
bool SpaceRules::corner_is_free(const SpaceTry& v, const SpaceFlags&) const {
  if (pitch.penalty_area_x - 5.0f > up * v.to.x || between(pitch.goal_area_half_width, pitch.penalty_area_half_width, 50.0f) > std::fabs(v.to.z)) return true;
  const int32_t by = w.at_ball;
  if (!is_player(by)) return false;
  if (off_up(v.ball_way) < 65.0f) return true;
  if (std::fabs(turn(w.on_pitch(by).facing, v.ball_way)) > 90.0f || (!t.told(1) && t.instructions[2] != 0 && apart(ball, v.to) > 35.0f)) return false;
  const Vec3& end = way_end(mine(v.man));
  return !(up * end.x > pitch.penalty_area_x - 7.0f && pitch.penalty_area_half_width > std::fabs(end.z) && !opponents_near(mine(v.man), 5.5f));
}
bool SpaceRules::dribbler_near(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t me = mine(v.man), by = t.holder;
  if (!is_player(by) || w.pitch->distance_squared(me, by) > 64.0f) return true;
  const float jog = w.metres_at(32.7f), goes = speed(by), slow = ramp_down(goes, jog, w.metres_at(22.5f)), way = direction(w.place(by), way_end(by));
  if (jog > goes || std::fabs(turn(way, w.pitch->bearing[i(by)][i(me)])) > 90.0f || std::fabs(turn(w.pitch->bearing[i(me)][i(by)], v.way)) > 90.0f || std::fabs(turn(way, v.way)) < 50.0f) return true;
  return guarded(by, way, 60.0f, slow * 5.0f + 4.0f, true);
}
bool SpaceRules::ball_is_loose(const SpaceTry& v, const SpaceFlags&) const {
  if (!is_player(t.holder) && (!is_player(t.receiver) || t.receiver / kShapeMen != t.side)) return true;
  const Vec3& p = his(v.man);
  if (apart(p, v.to) < 4.0f || sign(p.z - ball.z) == sign(v.to.z - ball.z) || std::fabs(ball.z) > pitch.penalty_area_half_width || ahead(ball, p, 8.0f)) return true;
  if (std::fabs(turn(v.ball_way, direction(ball, p))) < 45.0f || off_up(v.way) < 45.0f) return true;
  if (roams_in_front(v.man) && apart(v.to, ball) < 5.5f && pitch.goal.half_width + 2.0f > std::fabs(v.to.z)) return true;
  if (!ahead(ball, p, 5.0f) || ahead(their_line(), ball.x, -6.0f) || (v.from_ball <= v.from_me && v.from_ball <= 56.25f)) return false;
  return others_in_fan(ball, v.ball_way, 40.0f, std::min(std::sqrt(v.from_ball), 8.0f), 0.0f, false);
}
bool SpaceRules::before_holder(const SpaceTry& v, const SpaceFlags& f) const {
  const int32_t by = w.at_ball;
  if (roams_in_front(v.man) || f.contested || s.early_before || beside_toucher(v.man) || !is_player(by)) return true;
  const Vec3& p = his(v.man);
  const float wide = std::fabs(p.z), to_him = direction(ball, p), off = off_up(to_him);
  if (wide > pitch.goal_area_half_width + 1.0f && !(wide <= 18.0f && apart(ball, p) >= 6.0f && wide <= std::fabs(ball.z) && off <= 55.0f)) return true;
  if (level_squared(p, ball) < 42.25f || ball_up() > pitch.penalty_area_x - 11.0f || apart(p, ball) > 22.0f || !ahead(ball, p, 8.5f) || off > 65.0f || !beyond(v.man, -12.0f)) return true;
  if (std::fabs(turn(to_him, w.on_pitch(by).facing)) > 55.0f) {
    const Vec3& end = way_end(by);
    if (level_squared(w.place(by), end) < 1.0f || std::fabs(turn(direction(w.place(by), end), to_him)) > 55.0f) return true;
  }
  if (has_had_ball(2.0f) && !guarded(by, up_way, 120.0f, 7.5f, true)) return true;
  if (f.open && (has_had_ball(1.5f) || pitch.penalty_area_half_width > std::fabs(ball.z) || wide > std::fabs(ball.z) || apart(p, ball) < 3.0f || !beyond(v.man, -8.0f))) return true;
  if (!opponents_near(mine(v.man), 6.0f)) return false;
  const float reach = square(level(p, v.to) + 2.0f);
  for (const Neighbour& near : w.pitch->near[i(mine(v.man))][i(1 - t.side)])
    if (is_player(near.player) && ahead(their_line(), w.place(near.player).x, -8.5f) && reach > level_squared(v.to, w.place(near.player))) return false;
  return true;
}
bool SpaceRules::safe_dribble(const SpaceTry& v, const SpaceFlags&, int opponents) const {
  if (opponents > 1) return false;
  if (a.at_goal.known && mine(v.man) == a.at_goal.second && is_player(a.at_goal.player) && apart(v.to, a.at_goal.place) < 7.0f) return true;
  if (v.from_me > 196.0f || v.from_ball > 484.0f || off_up(v.way) < 75.0f || off_up(v.ball_way) > 20.0f) return false;
  if (others_in_fan(ball, v.ball_way, 30.0f, std::sqrt(v.from_ball) + 10.0f, 0.0f, true) || !is_player(w.at_ball)) return false;
  return std::fabs(turn(w.on_pitch(w.at_ball).facing, v.ball_way)) <= 75.0f;
}
bool SpaceRules::deep_dribble(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t by = t.holder;
  if (role(v.man) < Role::second_striker || ball_up() > 20.0f || !ahead(t.lines[i(1 - t.side)].back, ball.x, -17.0f) || !beyond(v.man, -17.0f) || level_squared(his(v.man), ball) > 100.0f) return false;
  return is_player(by) && !a.turns[i(by)] && off_up(w.on_pitch(by).facing) <= 85.0f && !guarded(by, up_way, 90.0f, 4.5f, true);
}
bool SpaceRules::beside_line(const SpaceTry& v, const SpaceFlags& f) const {
  const Vec3& p = his(v.man);
  const float aside = apart(v.to, ball);
  if (ahead(ball, p, 2.2f) || (ahead(ball, p, 0.0f) && aside > apart(p, v.to))) return true;
  if (roams_in_front(v.man) && ahead(ball, p, 1.2f) && pitch.goal.half_width + 2.0f > std::fabs(v.to.z) && v.from_ball > v.from_me) return true;
  if (ball_is_shut_in(v, f)) return true;
  float wide = 1.0f, near = 1.0f;
  if (const float x = ball_up(); x > 0.0f) {
    const float off = std::fabs(x - pitch.penalty_area_x);
    wide = off > 0.0f ? (off < pitch.penalty_area_x ? off / pitch.penalty_area_x : 1.0f) : 0.0f;
  }
  if (ball_up() < up * line) near = ramp_down(std::fabs(ball.x - line), 3.0f, 12.0f);
  return near * (wide * 5.0f + 5.0f) <= aside;
}
bool SpaceRules::gap_at_ball(const SpaceTry& v, const SpaceFlags& f) const {
  const Vec3& p = his(v.man);
  const float aside = apart(ball, v.to), behind = std::fabs(ball.x - v.to.x);
  if (t.part != 1 || pitch.goal_area_half_width > std::fabs(ball.z) || off_up(direction(ball, p)) < 20.0f || in_fan(p, ball, up_way, 75.0f, 100.0f, 0.0f)) return true;
  if ((ahead(ball, p, 0.0f) && aside > apart(p, v.to)) || ahead(ball, p, 8.0f) || aside > ramp_down(std::fabs(p.x - ball.x), 3.0f, 8.0f) * 8.0f) return true;
  if (zone(ball) != 0 && behind > 10.0f && ahead(ball, p, 2.0f) && others_in_fan(ball, up_way, 60.0f, behind + 5.0f, 0.0f, true)) return true;
  const int32_t by = w.at_ball;
  if ((f.shut && v.from_ball > 196.0f) || !is_player(by) || v.from_ball < 20.25f) return false;
  if (off_up(w.moves_to(by)) < 35.0f && speed(by) > w.metres_at(22.5f) * 0.9f) return false;
  const float sooner = std::fabs(std::sqrt(v.from_ball) - std::sqrt(v.from_me));
  const auto pressed = [&] { return opponents_near(by, 1.0f) || guarded(by, up_way, 120.0f, 5.0f, true) || guarded(by, up_way, 70.0f, 8.0f, true); };
  if (v.from_ball > v.from_me && ahead(ball, p, 0.0f) && sooner > 2.5f && (sooner > 7.0f || pressed())) return true;
  if (!f.shut && ahead(ball, p, 5.0f) && !ahead(their_line(), ball.x, -7.0f) && beyond(v.man, -4.0f) && sooner < 2.8f && pressed()) return true;
  if (ahead(ball, p, -2.5f) && v.from_ball > v.from_me && std::fabs(p.z) > std::fabs(ball.z) && std::fabs(v.to.z) > std::fabs(ball.z) && aside > 3.5f && std::fabs(p.z) > pitch.penalty_area_half_width &&
      off_up(v.ball_way) > 32.0f)
    return true;
  return ball_is_shut_in(v, f);
}
bool SpaceRules::clears_ball(const SpaceTry& v, const SpaceFlags& f) const {
  const int32_t by = w.at_ball;
  if (apart(v.to, ball) > 6.0f || !ahead(their_line(), ball.x, -14.0f) || apart(his(v.man), v.to) < 3.0f || !is_player(by)) return true;
  if (guarded(by, up_way, 35.0f, 100.0f, false) || guarded(by, up_way, 120.0f, 5.0f, false)) return true;
  return !f.same_side && v.from_ball > v.from_me && v.from_ball > 25.0f && ahead(ball, his(v.man), 6.0f);
}
bool SpaceRules::way_of_pass(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t by = w.at_ball;
  if (!is_player(by)) return false;
  const auto frames = static_cast<float>(frames_to_play(v.man, by));
  const float way = direction(ball, v.to);
  const auto in_it = [&](const Vec3& q) { return level_squared(q, ball) <= 16.0f && std::fabs(turn(direction(ball, q), way)) <= 45.0f; };
  for (int n = 0; n < kShapeMen; ++n) {      // the original looks at those who are NOT on the pitch any more, probably by mistake
    const PitchPlayer& q = w.on_pitch(other(n));
    if (!q.takes_part && (level_squared(q.position, ball) < 2.25f || in_it(q.position) || in_it(plus(q.position, frames, q.velocity)))) return false;
  }
  return true;
}
bool SpaceRules::comes_first(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t by = ball_man(), me = mine(v.man);
  const Vec3& p = his(v.man);
  if (!is_player(by) || beside_toucher(v.man) || zone(p) != 0 || has_had_ball(2.0f) || v.me_ball <= 144.0f || v.me_ball > 729.0f || w.pitch->near[i(me)][i(1 - t.side)][0].distance_squared <= 2.25f) return true;
  if (w.kept->squared[i(by)] < 16.0f && ahead(ball, p, 0.0f) && !guarded(by, up_way, 90.0f, 5.0f, true) && !guarded(by, up_way, 140.0f, 1.0f, true)) return true;
  const float goes = w.walker(by).way.count != 0 ? direction(w.place(by), way_end(by)) : direction(w.place(by), c.looks_at[i(by)]);
  if (std::fabs(turn(w.pitch->bearing[i(by)][i(me)], goes)) > 45.0f) return true;
  if (!beyond(v.man, -8.0f) && ahead(ball, p, -1.0f)) return false;
  if (!guarded(me, v.way, 80.0f, 20.0f, false) && !rival_within(v.to, v.from_me)) return true;
  for (int n = 0; n < kShapeMen; ++n) {
    const Vec3& q = w.place(other(n));
    if (w.on_pitch(other(n)).takes_part && t.other_roles[i(n)] != Role::none && level_squared(ball, q) >= 6.25f && cuts_way(ball, p, p, q, kQuietBall, t.rate) >= 0.0f) return true;
  }
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && n != v.man && mine(n) != by && level_squared(his(n), ball) < 400.0f && std::fabs(turn(w.pitch->bearing[i(by)][i(mine(n))], goes)) <= 45.0f) return true;
  return false;
}
// The middle of the midfield, but not behind a line little before the own defence. 0x140A513A0
float SpaceRules::midfield_line() const {
  float last = 200.0f, first = 0.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || before.seats[0][i(n)].row != static_cast<int32_t>(ShapeRow::midfield)) continue;
    last = std::min(last, his(n).x), first = std::max(first, his(n).x);
  }
  const float middle = between(first, last, 50.0f), least = t.own_lines().back + up * 7.8f;
  return up * middle > up * least ? middle : least;
}
bool SpaceRules::comes_to_ball(const SpaceTry& v, const SpaceFlags& f) const {
  if (f.shut || (f.clear && f.from_outside) || (f.same_side && v.me_ball < 100.0f) || !w.men[i(v.man)].offers_himself || v.me_ball > 400.0f) return true;
  const Vec3& p = his(v.man);
  const float way = direction(ball, p);
  if (off_up(way) > 35.0f || along(v.man) > pitch.penalty_area_x || ahead(their_line(), p.x, -1.0f) || !ahead(midfield_line(), p.x, 0.0f)) return true;
  const Neighbour& next = w.pitch->near[i(mine(v.man))][i(1 - t.side)][0];
  if (is_player(next.player) && next.distance_squared < 3.2399998f) return true;
  if (is_player(t.holder) && (!others_in_fan(ball, up_way, 130.0f, 7.5f, 0.0f, true) || std::fabs(turn(w.on_pitch(t.holder).facing, way)) > 95.0f)) return true;
  return level_squared(p, ball) < 42.25f;
}
bool SpaceRules::away_from_ball(const SpaceTry& v, const SpaceFlags&) const {
  if (std::fabs(v.to.x - ball.x) > 10.0f || apart(v.to, ball) > 10.0f) return true;
  const bool gone = beyond(v.man, -5.0f);
  const Vec3& p = his(v.man);
  if ((gone && v.from_me < 49.0f && v.from_ball > 25.0f && v.from_ball > v.from_me) || off_up(v.way) < 22.0f || side_of(v.way) != side_of(direction(p, ball))) return true;
  if (gone && apart(p, v.to) < 5.0f && !(off_up(v.way) >= 55.0f && apart(ball, v.to) <= 6.0f)) return true;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!w.on_pitch(other(n)).takes_part || t.other_roles[i(n)] == Role::none) continue;
    const Vec3& q = w.place(other(n));
    if (in_fan(q, ball, up_way, 90.0f, 25.0f, 0.0f) || in_fan(q, ball, up_way, 120.0f, 5.5f, 0.0f) || in_fan(q, ball, up_way, 160.0f, 2.5f, 0.0f)) return true;
  }
  return false;
}
bool SpaceRules::faces_pass(const SpaceTry& v, const SpaceFlags&) const {
  if (v.me_ball < 64.0f && v.from_ball < 64.0f) return true;
  const float far = ramp_up(std::sqrt(v.from_ball), 15.0f, 45.0f), behind = -6.5f - far * 2.5f;
  const Vec3& p = his(v.man);
  const int32_t by = w.at_ball;
  if (!beyond(v.man, behind) || !ahead(line, p.x, behind) || !is_player(by)) return true;
  const float facing = w.on_pitch(by).facing, most = 90.0f - far * 30.0f;
  if (most > std::fabs(turn(facing, v.ball_way)) || short_and_soon(v, by) || runs_well(v)) return true;
  const float off = std::fabs(turn(facing, direction(w.place(by), v.to)));
  if (most > off || (w.pitch->distance_squared(mine(v.man), by) < 100.0f && off_up(w.pitch->bearing[i(by)][i(mine(v.man))]) > 45.0f)) return true;
  if (off_up(facing) < 65.0f && off < 140.0f && apart(p, ball) < 14.0f && beyond_their_line(by, -6.0f) && beyond(v.man, -6.0f)) return true;
  return w.kept->squared[i(by)] < 16.0f && !guarded(by, up_way, 120.0f, 5.0f, true) && ahead(ball, p, 0.0f) && !beyond(v.man, -6.5f);
}
bool SpaceRules::pass_by_foot(const SpaceTry& v, const SpaceFlags& f) const {
  const int32_t by = w.at_ball;
  if (!is_player(by) || (v.from_ball < 64.0f && v.me_ball < 42.25f) || (std::fabs(ball.x - v.to.x) < 5.0f && v.from_ball < 144.0f) || short_and_soon(v, by) || runs_well(v)) return true;
  float facing = w.on_pitch(by).facing;
  if (v.from_ball > 576.0f && std::fabs(turn(facing, v.beyond_way)) > 135.0f) return false;
  if (!beyond(v.man, -8.5f)) return true;
  if (!is_player(t.holder) && w.kept->squared[i(by)] > 6.25f) facing = w.kept->to_ball(by);
  const float off = std::fabs(turn(v.beyond_way, facing));
  if (off < 90.0f) return true;
  const float reach = square(ramp_down(off, 55.0f, 135.0f) * 12.0f + 5.0f);
  if (reach > v.from_ball && v.me_ball < 144.0f && (off < 88.0f || !f.same_side)) return true;
  if (!f.from_outside) return false;
  const Vec3 &from = w.place(by), &end = way_end(by);
  const float off_goal = off_up(facing);
  if (off_goal < 92.0f && off < 95.0f && along(v.man) > up * from.x && v.from_ball < 1764.0f) return true;
  const auto far_off = [&](float degrees) { return degrees >= 65.0f && (reach <= v.from_ball || degrees >= 95.0f); };
  const float goes = direction(from, end);
  const bool turned = level_squared(from, end) <= 1.44f || std::fabs(turn(facing, goes)) >= 110.0f || far_off(std::fabs(turn(goes, v.beyond_way)));
  const auto closed = [&](float side) { return guarded(by, side, 130.0f, 3.0f, true) || far_off(std::fabs(turn(side, v.ball_way))); };
  return !(turned && (off_goal <= 140.0f || w.kept->squared[i(by)] >= 36.0f || (closed(0.0f) && closed(180.0f))));
}
bool SpaceRules::in_time(const SpaceTry& v, const SpaceFlags&) const {
  if (is_player(t.holder) || !is_player(w.at_ball) || !guarded(mine(v.man), v.way, 90.0f, 30.0f, false)) return true;
  return frames_to_play(v.man, w.at_ball) <= frames_to(mine(v.man), v.to) + w.frames(0.2f);
}
bool SpaceRules::beats_others(const SpaceTry& v, const SpaceFlags&) const {
  if (v.from_ball < 324.0f) return true;
  Vec3 meets = v.to;
  go(meets, wrapped_degrees(up_way), 10.0f);
  const float takes = level(ball, meets) / ((wish(2) > 0 ? 92000.0f : 85000.0f) / (t.rate * 3600.0f)) * 1.3f;
  for (const int32_t q : ordered_others(w.kept->goal(up).along)) {
    if (!is_player(q)) return true;
    if (q == w.their_keeper) continue;
    if (!ahead(his(v.man), w.place(q), -15.0f)) return true;
    if (level_squared(w.place(q), meets) > 900.0f) continue;
    const auto needs = static_cast<float>(frames_to(q, meets));
    if (takes > needs && std::abs(static_cast<int32_t>(takes - needs)) > w.frames(0.1f)) return false;
  }
  return true;
}
bool SpaceRules::asked_way(const SpaceTry& v, const SpaceFlags&) const {
  const int32_t by = own_at_ball();
  return !is_player(by) || std::fabs(turn(m.players[i(by)].wants_to, v.beyond_way)) <= ramp_down(std::sqrt(v.from_ball), 20.0f, 42.0f) * 40.0f + 65.0f;
}
bool SpaceRules::shuts_wing(const SpaceTry& v, bool wide) const {
  const Vec3& p = his(v.man);
  if (!is_player(w.at_ball) || pitch.penalty_area_half_width > std::fabs(ball.z) || !same_half(p, ball) || std::fabs(p.z) > std::fabs(ball.z)) return false;
  const float more = wide ? 0.8f : 0.0f;
  if (ahead(ball, p, more + 5.0f) && !ahead(their_line(), ball.x, -10.0f - more)) return false;
  return (ball_up() <= pitch.penalty_area_x - 12.0f ? pitch.penalty_area_half_width : pitch.goal_area_half_width) + 0.8f - more <= std::fabs(v.to.z) && has_open_wing(wide);
}
bool SpaceRules::meets_ball(const SpaceTry& v) const {
  constexpr int32_t kGetsBall = 5;           // a kind of work
  const int32_t by = w.at_ball, touch = w.touch_kind;
  if (is_player(t.holder) || w.men[i(v.man)].kind == 32 || !((touch >= 1 && touch <= 3) || touch == 16) || !is_player(by)) return false;
  const Vec3& from = t.real_ball;
  Vec3 end = w.walker(by).work == kGetsBall ? way_end(by) : ball;
  go(end, wrapped_degrees(direction(from, end)), 1.2f);
  const std::optional<Vec3> there = crossing(his(v.man), v.to, from, end);
  if (!there) return false;
  const int32_t frames = frames_to(mine(v.man), *there);
  if (frames >= BallPath::kPoints || frames <= w.frames(0.2f)) return false;
  const Vec3& then = c.path->point(frames).position;
  if (then.y > 2.2f || level_squared(*there, then) > 64.0f) return false;
  const float a_frame = across(c.path->velocity) / static_cast<float>(static_cast<uint32_t>(w.frames(1.0f)));
  return a_frame > 0.0f && static_cast<float>(frames) <= static_cast<float>(static_cast<uint32_t>(w.frames(0.5f))) + level(from, *there) / a_frame;
}
bool SpaceRules::room_at_side(const SpaceTry& v, const SpaceFlags&) const {
  const Vec3& p = his(v.man);
  if (ahead(their_line(), ball.x, -15.0f) || apart(p, v.to) > 5.0f || apart(ball, v.to) > 8.0f || off_up(direction(ball, p)) > 30.0f || v.from_ball < 256.0f) return true;
  for (const int32_t q : ordered_others(w.kept->goal(up).along)) {
    if (!is_player(q) || !ahead(p, w.place(q), -1.0f)) return true;
    if (level_squared(w.place(q), v.to) <= square(std::sqrt(v.from_ball) - 5.0f) && std::fabs(turn(v.ball_way, direction(ball, w.place(q)))) <= 40.0f) return false;
  }
  return true;
}
bool SpaceRules::pass_is_free(const SpaceTry& v, const SpaceFlags& f) const {
  const int32_t by = w.at_ball;
  return !f.same_side || f.sent || wish(2) > 0 || ahead(their_line(), ball.x, -15.0f) || off_up(v.ball_way) > 32.0f || !is_player(by) || !guarded(by, v.ball_way, 90.0f, 3.5f, true);
}
bool SpaceRules::strong_foot(const SpaceTry& v, const SpaceFlags& f) const {
  const int32_t by = own_at_ball();
  if (!is_player(by)) return true;
  const RunMan& gives = plans_of(by);
  if (gives.weak_foot >= 3) return true;
  const float good = ramp_up(static_cast<float>(gives.weak_foot), 0.0f, 2.0f);
  if (v.from_ball <= square(good * 8.0f + 20.0f) || (!f.same_side && v.from_ball <= 1024.0f)) return true;
  const Vec3 step = w.expected(by);
  const float asks = m.players[i(by)].wants_to, off = turn(asks, v.ball_way);
  const float slow = ramp_down(step.z * step.z + step.x * step.x, kmh(5.0f), kmh(15.0f));      // the original compares the square with what is none
  if (std::fabs(off) <= slow * 15.0f + 10.0f + good * 10.0f && v.from_ball <= square(good * 15.0f + 22.0f)) return true;
  return gives.foot != 0 ? off < 0.0f : off >= 0.0f;
}

bool SpaceRules::ball_from_outside(int man) const {
  const int32_t by = w.at_ball;
  if (!is_player(by) || !outermost_forward(by) || ball_up() > pitch.penalty_area_x - 2.0f) return false;
  const Role plays_as = role(man);
  return plays_as > Role::centre_back && plays_as != Role::defensive_midfielder;
}
void SpaceRules::look_at_pass(const SpaceTry& v, float least, SpaceFlags& flags) const {
  const Vec3& p = his(v.man);
  flags.same_side = same_way(p, ball, v.to);
  flags.shut = flags.contested = true;
  const float way = direction(p, v.to);
  for (int k = 0; k < 5; ++k) {
    Vec3 to = v.to;
    go(to, wrapped_degrees(way), static_cast<float>(k) * 3.5f);
    if (up * to.x > pitch.goal.line) continue;
    const float passes = direction(ball, to);
    bool near = false, cut = false;
    for (int n = 0; n < kShapeMen && !cut; ++n) {
      const Vec3& q = w.place(other(n));
      if (!w.on_pitch(other(n)).takes_part || t.other_roles[i(n)] == Role::none || std::fabs(turn(passes, direction(ball, q))) > 65.0f) continue;
      const float off = cuts_way(ball, to, p, q, kBallSpeed, t.rate, flags.same_side);
      near |= off >= 0.0f;
      cut = off >= least;
    }
    if (cut) continue;
    flags.shut = false;
    if (!near) {
      flags.contested = false;
      return;
    }
  }
}

}  // namespace pes::match
