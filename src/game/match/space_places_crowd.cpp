// A run into a free room: with the ball before the goal somebody runs through between the others.
#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/ball_frame.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/space_places.h"
#include "match/team_tasks.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::turn, math::wrapped_degrees;

bool SpacePlaces::runs_through_crowd(int man) const {
  constexpr int32_t kPassTouch = 3;          // a kind of the last touch (open)
  const int32_t by = w.at_ball;
  if (plays_as(man) < Role::centre_midfielder || has_style(man, 13) || !is_player(by)) return false;
  const int at_ball = by % kShapeMen;
  const bool farther = has_style(man, 9) && plays(4, man) && plays(4, at_ball) && has_style(at_ball, 3);
  if (w.touch_kind == kPassTouch && (w.touch_detail == 3 || w.touch_detail == 5)) return false;
  if (a.crowd.known && (a.crowd.men >> man & 1U) != 0) return false;
  const Vec3& p = his(man);
  const float x = along(man), edge = pitch.penalty_area_x, wing = pitch.penalty_area_half_width;
  if (std::fabs(p.z) > wing + 2.0f || x > edge - 5.0f || (ball_up() > edge + 5.5f && pitch.goal_area_half_width > std::fabs(ball.z)) || ball_up() > pitch.goal_area_x || std::fabs(ball.z) > wing) return false;
  if (apart(p, ball) > 17.0f || ahead(ball, p, -2.5f) || ahead(w.place(by), p, -2.5f) || (apart(p, ball) > 10.0f && off_up(direction(ball, p)) < 110.0f) || level_squared(p, ball) > (farther ? 1024.0f : 625.0f)) return false;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || n == man || now[i(n)].task != Run::chance) continue;
    const int32_t how = manner(n, 0);
    if (how == 14 || how == 16 || how == 20 || how == 21) return false;
    const Vec3& q = his(n);
    if (same_way(ball, q, p) && apart(q, ball) < 8.0f && along(n) > x && !ahead(ball, q, -3.0f)) return false;
  }
  int before_ball = 0, in_area = 0;
  const Men near_goal = ordered(w.kept->goal(up).squared);
  for (const int n : near_goal) {
    if (n == kNone) break;
    if (mine(n) == by) continue;
    if (ball_up() > along(n)) break;
    ++before_ball;
  }
  for (const int n : near_goal) {
    if (n == kNone || edge + 1.5f > along(n)) break;
    in_area += std::fabs(his(n).z) <= 15.0f && (pitch_area(pitch, his(n).x, his(n).z, static_cast<int>(up)) & kPenaltyArea) != 0;
  }
  Vec3 there;
  return before_ball < 3 && in_area <= 2 && crowd_place(man, false, there) >= 0.0f;
}

bool SpacePlaces::is_first_at_crossing(int man) const {
  const int32_t me = mine(man), by = t.holder;
  if (!is_player(by) || w.walker(by).pace == 5 || w.walker(by).pace == 0) return false;
  const Vec3 &at = w.place(by), &p = his(man);
  Vec3 end = at;
  go(end, wrapped_degrees(direction(at, way_end(by))), 10.0f);
  const WayPoints& way = w.walker(me).way;
  if (kmh(4.0f) > whole(w.expected(by)) || way.count <= 1) return false;
  for (int k = 1; k < way.count; ++k) {
    if (w.walker(me).next > k) continue;
    const Vec3 &to = way.point[i(k)], &from = way.point[i(k - 1)];
    const std::optional<Vec3> meets = ways_cross(from, to, at, end);
    if (!meets || (level_squared(from, to) > level_squared(p, to) && level_squared(p, from) > level_squared(*meets, from)) || level_squared(at, *meets) > level_squared(p, *meets)) continue;
    return frames_to(me, *meets) > frames_to(by, *meets);
  }
  return false;
}

bool SpacePlaces::passes_ball_man(int man, const Vec3& to) const {
  const int32_t by = own_at_ball();
  const Vec3& p = his(man);
  const float z = is_player(t.holder) && is_player(by) ? later(by, 0.4f).z : ball.z, aside = std::fabs(p.z - z), wing = pitch.penalty_area_half_width;
  if (aside > 10.0f || apart(p, to) > 15.0f || (aside > 4.0f && std::fabs(z) > wing)) return false;
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone) return true;
    if (n == man || mine(n) == by) continue;
    const Vec3& q = his(n);
    if (!ahead(p, q, -7.0f)) return true;
    const float off = q.z - z;
    if (sign(off) != sign(z - p.z) || std::fabs(off) > 12.0f) continue;
    if (std::fabs(to.z) <= wing && (opponents_near(mine(n), 4.0f) || guarded(mine(n), up_way, 90.0f, 8.0f, true))) continue;
    return false;
  }
  return true;
}

// How much room there is for a way that goes through an area.
int32_t SpacePlaces::room_in(int man, const Area& area) const {
  const int32_t me = mine(man), by = own_at_ball();
  const Vec3& p = his(man);
  const float middle = is_player(t.holder) && is_player(by) ? later(by, 0.4f).z : ball.z;
  const auto his_side = [&](const Vec3& q) { return sign(q.z - middle) == sign(area.middle.z - middle); };
  const auto by_goal = ordered_others(w.kept->goal(up).squared);

  float nearest = 100000.0f;
  int men = 0;
  for (const int32_t q : by_goal) {
    if (!is_player(q)) break;
    if (q == w.their_keeper || std::fabs(p.x - w.place(q).x) < 2.0f || !area.holds(w.place(q))) continue;
    ++men, nearest = std::min(nearest, apart(w.place(q), area.middle));
  }
  int32_t room = men > 2 ? 85 : men != 0 ? 90 : 100;
  if (men != 0 && nearest < 1.5f) room -= 5;

  int beside = 0, running = 0;
  for (const int n : ordered(w.kept->goal(up).squared)) {
    if (n == kNone) break;
    if (n == man || mine(n) == by) continue;
    if (!ahead(p, his(n), -3.0f)) break;
    if (his_side(his(n))) beside += apart(area.middle, his(n)) < 12.0f, running += runs(n);
  }
  if (beside > 2) room -= 10;
  if (running != 0) room -= 10;

  const int goes = goes_to_ball();
  const auto counts = [&](int32_t q) { return (goes == kNone || q != other(goes)) && q != w.their_keeper && q != t.other_nearest; };
  for (const int32_t q : by_goal) {
    if (!is_player(q)) break;
    if (!counts(q)) continue;
    const Vec3& at = w.place(q);
    if (along(man) > up * at.x) break;
    const size_t n = i(q % kShapeMen);
    if (!ahead(ball, at, -2.0f) || !his_side(at) || (t.others[n].task == Task::marks && w.followed[n] != me) || !area.holds(at)) continue;
    room -= 15;
    break;
  }
  if (w.side_within(t.side, area.middle, 3.0f, 0, 1U << man | (is_player(by) ? 1U << (by % kShapeMen) : 0U)) != 0) room -= 5;
  if (w.side_within(1 - t.side, {their_line(), 0.0f, area.middle.z}, 3.0f, 0, goes != kNone ? 1U << goes : 0U) != 0) room -= 10;
  float least = 10000.0f;
  for (const int32_t q : ordered_others(w.kept->goal(up).along)) {
    if (!is_player(q)) break;
    if (!counts(q)) continue;
    const Vec3& at = w.place(q);
    if (!ahead(p, at, 3.0f) || !ahead(their_line(), at.x, -7.0f)) break;
    least = std::min(least, apart(at, area.middle));
  }
  return std::clamp(static_cast<int32_t>(static_cast<float>(room) - ramp_down(least, 0.0f, 12.0f) * 10.0f), 0, 100);
}

float SpacePlaces::crowd_place(int man, bool strict, Vec3& out) const {
  const int32_t me = mine(man), by = own_at_ball();
  if (!is_player(by)) return -1.0f;
  const bool held = is_player(t.holder);
  const Vec3 from = held ? later(by, 0.3f) : ball;
  const Vec3& p = his(man);
  const float his_end_way = direction(p, way_end(me)), his_moves = w.moves_to(me), x_line = line_at_pass(man);
  const bool first = is_first_at_crossing(man);

  // To which side the man with the ball goes.
  std::optional<float> side_of_ball;
  if (held) {
    const Vec3 &at = w.place(by), &end = way_end(by);
    const auto goes_aside = [&](float way, float least) { const float off = off_up(way); return off >= 30.0f && off <= 150.0f && kmh(least) <= across(w.expected(by)); };
    if (level_squared(at, end) >= 4.0f && goes_aside(direction(at, end), 4.0f)) {
      side_of_ball = sign(end.z - at.z);
    } else if (goes_aside(w.moves_to(by), 5.0f)) {
      Vec3 then = at;
      go(then, w.moves_to(by), 10.0f);
      side_of_ball = sign(then.z - at.z);
    }
  }
  const bool has_time = ball_man_is_free();
  const Men mates = ordered(w.kept->goal(up).squared);
  const auto mate_is_there = [&](const Area& area, float z, float side) {
    for (const int n : mates) {
      if (n == kNone) return false;
      if (n == man || mine(n) == by) continue;
      const Vec3& q = his(n);
      const Vec3 then = along_way(w.walker(mine(n)), q, w.frames(0.5f), across(w.expected(mine(n))), t.rate);
      if ((area.holds(then) || area.holds(q)) && (std::fabs(p.x - q.x) > 3.0f || (std::fabs(z) > 14.0f && std::fabs(z - p.z) > 7.0f))) return true;
      if (runs(n) && std::fabs(q.x - ball.x) < 8.0f && apart(q, ball) < 10.0f && sign(q.z - ball.z) == side) return true;
    }
    return false;
  };

  int32_t best = -10000;
  float least_off = 10000.0f, result = -1.0f;
  for (const float side : {1.0f, -1.0f}) {
    const float step = side + side;
    for (float z = (step + from.z) + step; std::fabs(from.z - z) <= 12.0f && std::fabs(z) <= pitch.half_width - 5.0f; z += step) {
      const Vec3 at{from.x, 0.0f, z};
      if (apart(p, at) > 14.0f || (sign(p.z - from.z) != side && !passes_ball_man(man, at))) continue;
      if (ball_up() > pitch.penalty_area_x && std::fabs(ball.z) > pitch.goal_area_half_width + 2.0f && sign(ball.z) == side) continue;
      if ((has_time && apart(ball, at) < 8.0f) || !keeps_lane(look(man, at, 0), {})) continue;
      const float goal = up * pitch.goal.line, near = p.x - up * 3.0f;
      const Area area{{((goal - near) * 0.5f) + near, 0.0f, (((z - 3.0f) - (z + 3.0f)) * 0.5f) + (z + 3.0f)}, std::fabs(near - goal), std::fabs((z + 3.0f) - (z - 3.0f))};
      const float far = level_squared(p, at), aside = square(std::fabs(from.z - z));
      if ((std::fabs(z - from.z) < 5.0f && far > aside) || (side_of_ball && far > aside && aside < 64.0f && *side_of_ball == side)) continue;
      const float way = direction(p, at);
      if (strict && !first && ((std::fabs(turn(his_end_way, way)) > 40.0f && apart(p, at) > 2.0f) || std::fabs(turn(way, his_moves)) > 40.0f)) continue;
      if (mate_is_there(area, z, side)) continue;
      const Vec3 on_line{x_line, 0.0f, z};
      if (a.lane_worth[i(man)][i(strip_of(pitch, z))] < 20 || is_taken(man, on_line, true, false)) continue;
      int32_t room = room_in(man, area);
      if (strict && sign(way_end(me).z - from.z) != sign(area.middle.z - from.z)) room -= 10;
      const float off = off_up(way);
      if (room > best || (room >= best && least_off > off)) out = at, least_off = off, best = room, result = static_cast<float>(room);
    }
  }
  return result;
}

}  // namespace pes::match
