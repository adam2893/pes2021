// A run into a free room: the lanes of two metres on the line of the others, of which the best one is taken.
#include <algorithm>
#include <bit>
#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/hold_before_line.h"
#include "match/holder_sight.h"
#include "match/kick_order.h"
#include "match/pitch_lines.h"
#include "match/shape_turnover.h"
#include "match/space_places.h"
#include "match/team_tasks.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr float kPassSpeed = 18.0555572509766f;      // metres in a second: 65 km/h
constexpr int32_t kHoldsPlace = 48;  // a kind of work
}  // namespace

SpaceLimits SpacePlaces::limits(int man) const { return a.limits[s.chance_to_attack == 2 || has_style_for_it(man) || wide_forward(man)]; }

int SpacePlaces::nearest_other(const Vec3& place) const {
  int best = kNone;
  float least = 1000000.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!w.on_pitch(other(n)).takes_part) continue;
    if (const float far = level_squared(w.place(other(n)), place); least > far) least = far, best = n;
  }
  return best;
}
int SpacePlaces::goes_to_ball() const {
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part && t.others[i(n)].task == Task::to_ball) return n;
  return kNone;
}

// What makes a lane count as free though the others are near it.

bool SpacePlaces::steps_up(int man, const Vec3& to, bool going, bool beside, bool roams, bool past) const {
  const Vec3& p = his(man);
  if ((!going && !beside && !roams) || past || !runs_home(man) || level_squared(p, to) > square(beside ? 6.5f : 4.0f)) return false;
  const Vec3 end = run_on(man, p, to);
  const float way = direction(p, to);
  if (across(w.expected(mine(man))) > kmh(10.0f) && std::fabs(turn(w.moves_to(mine(man)), way)) > 20.0f) return false;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!in_role(n)) continue;
    const Vec3& q = w.place(other(n));
    if ((std::fabs(turn(way, direction(p, q))) < 26.0f && apart(to, q) < 3.0f) || cuts_way(ball, end, p, q, kPassSpeed, t.rate) >= 0.0f) return false;
  }
  return true;
}
bool SpacePlaces::goes_straight_on(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  if (!beyond(man, -5.0f) || apart(to, p) > 5.5f || zone(p) != 0 || up * to.x > pitch.penalty_mark_x) return false;
  const float way = direction(p, to);
  if (off_up(way) > 65.0f && apart(p, to) > 3.0f) return false;
  const bool called = wish(2) > 0;
  if (!called && !ahead(their_line(), ball.x, -10.0f)) return false;
  if (off_up(direction(ball, to)) < 35.0f && off_up(direction(ball, p)) < 35.0f) return false;
  if (!called && along(man) > ball_up() && std::fabs(p.x - ball.x) > 8.0f) return false;
  if (rank(w.kept->goal(up).along, man) > 2 || (called ? level_squared(to, ball) > 1024.0f : level_squared(p, ball) > 256.0f)) return false;
  const float far = level_squared(p, to);
  for (size_t k = 0; k < 4; ++k) {
    const int32_t q = w.pitch->near[i(mine(man))][i(1 - t.side)][k].player;
    if (!is_player(q) || far > level_squared(w.place(q), to)) return false;
  }
  return !guarded(mine(man), way, 40.0f, 15.0f, false);
}
bool SpacePlaces::only_ball_man_near(int, const Vec3& to) const {
  const int goes = goes_to_ball();
  if (goes == kNone) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part && n != goes && level_squared(w.place(other(n)), to) < 25.0f) return false;
  return nearest_other(to) == goes;
}
bool SpacePlaces::beats_cover(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  if (!same_way(p, ball, to) || off_up(direction(ball, to)) < 40.0f) return false;
  const int n = nearest_other(to);
  if (n == kNone) return false;
  const Vec3& q = w.place(other(n));
  if (same_way(q, to, ball)) return false;
  const float then = level_squared(later(other(n), 0.4f), to);
  return then >= 2.25f && level_squared(p, to) <= then && off_up(direction(ball, q)) >= 32.0f;
}
bool SpacePlaces::leaves_behind(int man, const Vec3& to) const {
  if (off_up(direction(his(man), to)) > 65.0f) return false;
  const int n = nearest_other(to);
  return n != kNone && off_up(w.pitch->bearing[i(mine(man))][i(other(n))]) >= 95.0f;      // a last comparison of the original compares his distance with itself
}
bool SpacePlaces::comes_first_there(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  const float way = direction(p, to);
  if (std::fabs(p.x - to.x) > 10.0f || (off_up(way) > 65.0f && apart(p, to) > 3.0f) || level_squared(p, to) > 225.0f) return false;
  int32_t nearest = kNone;
  float least = 1000000.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n);
    if (!w.on_pitch(q).takes_part || std::fabs(turn(way, wrapped_degrees(w.pitch->bearing[i(mine(man))][i(q)]))) > 90.0f) continue;
    if (const float far = level_squared(w.place(q), to); least > far) least = far, nearest = q;
  }
  if (nearest == kNone) return false;
  const Vec3 meets = beyond_target(man, to);
  return frames_to(mine(man), meets) < frames_to(nearest, meets);
}
bool SpacePlaces::splits_defence(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  if (std::fabs(to.z) > 12.0f || (role(man) < Role::second_striker && !has_style(man, 9)) || up * to.x > pitch.penalty_area_x + 5.0f || level_squared(p, to) > 64.0f) return false;
  const float aside = apart(to, ball);
  if (off_up(direction(p, to)) > 35.0f || aside < 6.0f || aside > 18.0f || !ahead(line, ball.x, -8.0f) || off_up(direction(ball, to)) < 55.0f) return false;
  float least_right = 1000.0f, least_left = 1000.0f, right = 0.0f, left = 0.0f;
  for (const int32_t q : ordered_others(w.kept->goal(up).along)) {
    if (!is_player(q)) break;
    if (q == w.their_keeper) continue;
    const Vec3& at = w.place(q);
    if (along(man) > up * at.x) break;
    if (!a.no_seat[i(q % kShapeMen)]) continue;
    const float off = at.z - p.z, far = std::fabs(off);
    if (sign(off) > 0.0f) {
      if (least_right > far) least_right = far, right = at.z;
    } else if (least_left > far) {
      least_left = far, left = at.z;
    }
  }
  return least_right < 500.0f && least_left < 500.0f && std::fabs(right - left) >= 1.5f && to.z <= right && left <= to.z;
}
// The original looks up the task of the man of this team who has the same number as the opponent.
bool SpacePlaces::followers_drawn_off(int man, const Vec3& to) const {
  for (int n = 0; n < kShapeMen; ++n) {
    if (!w.on_pitch(other(n)).takes_part || level_squared(w.place(other(n)), to) > 16.0f) continue;
    if (task(n) != Task::marks) return false;
    const int32_t whom = w.followed[i(n)];
    if (!is_player(whom) || whom == mine(man) || !beyond(whom % kShapeMen, 6.5f)) return false;
  }
  return true;
}
bool SpacePlaces::close_to_toucher(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  return level_squared(p, to) <= 42.25f && beyond(man, -5.5f) && std::fabs(p.z) < pitch.goal_area_half_width + 4.0f && w.kept->squared[i(mine(man))] < 289.0f;
}
bool SpacePlaces::wanted_by_holder(int man, const Vec3& to) const {
  const Vec3& p = his(man);
  return wish(1) > 0 && std::fabs(p.x - ball.x) <= 7.0f && apart(p, ball) <= 15.0f && apart(to, p) <= 12.0f && (role(man) >= Role::second_striker || beyond(man, -5.0f));
}
bool SpacePlaces::beside_goal_man(const Vec3& to) const { return a.at_goal.known && is_player(a.at_goal.player) && apart(to, a.at_goal.place) <= 7.0f; }

// What else the original asks about a lane.

bool SpacePlaces::fits_manner(int man, const Vec3& to) const {
  const float goal_area = pitch.goal_area_half_width, wing = pitch.penalty_area_half_width, wide = std::fabs(to.z);
  switch (task(man) == Run::chance ? manner(man, 4) : 0) {
    case 1: return wide <= goal_area + 3.0f;
    case 2: return wide >= wing + 2.0f;
    case 3: return goal_area + 3.0f <= wide && wide <= wing;
    case 4: {
      const Vec3 then = soon(man, 0.5f);
      const float side = std::bit_cast<float>(manner(man, 24));
      return apart(to, ball) >= 5.0f && off_up(direction(then, to)) >= 40.0f && sign(to.z - ball.z) == side && sign(to.z - then.z) == side;
    }
    default: return true;
  }
}
bool SpacePlaces::is_near_enough_line(int man) const {
  const Vec3& p = his(man);
  const float theirs = their_line();
  return (zone(p) == 0 && ahead(theirs, p.x, -10.0f)) || (ahead(theirs, ball.x, -12.0f) && ahead(theirs, p.x, -7.0f) && apart(ball, p) < 14.0f);
}
bool SpacePlaces::neighbours_free(int man, int lane, int32_t least, bool shut) const {
  const bool strict = !is_near_enough_line(man) && !has_room();
  const int32_t needed = strict ? 15 : 30;
  if (least < needed) return false;
  const Vec3 to{line, 0.0f, lane_z(lane)};
  if (role(man) >= Role::second_striker && (!shut || is_free_kick()) && up * line > pitch.penalty_area_x - 5.0f && level_squared(his(man), to) < 225.0f && level_squared(ball, to) < 225.0f) return true;
  for (int k = 1; k <= (strict ? 2 : 1); ++k) {
    const auto shut_lane = [&](int beside) { const int32_t free = their_strip(beside); return free < least - needed && free < (k == 1 ? 85 : 70); };
    if ((lane >= k && shut_lane(lane - k)) || (lane + k <= kStrips && shut_lane(lane + k))) return false;
  }
  return true;
}
bool SpacePlaces::worth_going(int man, float worth) const {
  if (wish(0) <= 0 || wish(1) > 0 || wish(2) > 0) return true;
  const bool style = has_style(man, 0);
  if (worth > (style ? 15.0f : 30.0f) || w.run_frames > w.frames(4.0f)) return true;
  if (ahead(ball, his(man), -3.5f) && level_squared(his(man), ball) < (style ? 256.0f : 121.0f)) return true;
  return ball_up() > pitch.penalty_area_x && pitch.penalty_area_half_width > std::fabs(ball.z);
}
float SpacePlaces::crowded(const Vec3& to) const {
  const float theirs = their_line();
  float most = 0.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!w.on_pitch(other(n)).takes_part) continue;
    const Vec3& q = w.place(other(n));
    most = std::max(most, std::min(ramp_down(up * theirs - up * q.x, 1.8f, 5.0f), ramp_down(level(q, to), 5.0f, 8.5f)));
  }
  return most;
}
bool SpacePlaces::keeps_direction(int man, const Vec3& to, const Vec3& best) const {
  if (!is_going(man) || s.men[i(man)].stage != 1 || beyond(man, 0.2f)) return true;
  const Vec3 end = run_end(man), then = soon(man, 0.2f);
  const float way = direction(then, end);
  if (off_up(way) >= 70.0f || ahead(line_at_pass(man), then.x, -0.2f)) return !(apart(end, best) < apart(end, to));
  return !(std::fabs(turn(way, direction(then, best))) < std::fabs(turn(way, direction(then, to))));
}
bool SpacePlaces::keeps_side(int man, const Vec3& to, const Vec3& best) const {
  if (!is_going(man) || s.men[i(man)].stage != 1 || beyond(man, -2.0f)) return true;
  const Vec3 then = soon(man, 0.2f);
  if (off_up(direction(then, to)) < 15.0f || same_way(then, ball, to) || apart(best, ball) > apart(to, ball)) return true;
  const Vec3& p = his(man);
  const float way = direction(p, to);
  for (const Neighbour& near : w.pitch->near[i(mine(man))][i(1 - t.side)]) {
    if (!is_player(near.player) || near.distance_squared < 225.0f) return true;
    const Vec3& q = w.place(near.player);
    if (same_way(p, q, ball) || !ahead(p, q, -1.0f)) continue;
    const float to_him = direction(p, q);
    if (off_up(way) <= off_up(to_him) && std::fabs(turn(way, to_him)) <= 75.0f) return false;
  }
  return true;
}
bool SpacePlaces::ends_offside(int man, const Vec3& to) const {
  const int32_t me = mine(man);
  const Neighbour& near = w.pitch->near[i(me)][i(1 - t.side)][0];
  const Vec3 step = w.expected(me);
  if (!is_player(near.player) || near.distance_squared > 56.25f || square(kmh(16.0f)) > step.z * step.z + step.x * step.x || off_up(w.moves_to(me)) > 80.0f) return false;
  const Vec3 then = soon(man, 0.3f);
  Vec3 beyond_it = to;
  go(beyond_it, direction(then, to), 30.0f);
  WayPoints way;
  way.count = 3, way.point[0] = then, way.point[1] = to, way.point[2] = beyond_it;
  return runs_offside(*this, man, on_new_way(way), 3, -1.0f);
}
bool SpacePlaces::runs_again(int man) const {
  const int32_t me = mine(man), by = t.holder;
  if ((task(man) != Run::chance && task(man) != Run::counter) || way_lasts(man) < w.frames(0.2f) || w.men[i(man)].kind != kHoldsPlace || manner(man, 0) == 3 || !beyond(man, -15.0f)) return false;
  if (!is_player(by) || !beyond_their_line(by, -12.0f) || off_up(w.on_pitch(by).facing) > 135.0f) return false;
  const Vec3 &p = w.place(me), &at = w.place(by);
  if (std::fabs(p.z) > std::fabs(at.z) && same_half(p, at) && std::fabs(p.z) > pitch.penalty_area_half_width) return false;
  return !guarded(by, up_way, 90.0f, std::max(5.0f, std::fabs(at.x - their_line())) + 5.0f, true) && !guarded(by, up_way, 180.0f, 7.0f, true);
}
bool SpacePlaces::roams_near_ball(int man) const {
  return roams_in_front(man) && pitch.penalty_area_x - 5.0f <= along(man) && std::fabs(his(man).z) <= pitch.goal_area_half_width && w.kept->squared[i(mine(man))] <= 64.0f;
}
bool SpacePlaces::many_allowed(int man) const {
  const int32_t by = w.at_ball, me = mine(man);
  if (s.chance_to_attack != 2 || !is_player(by) || by == me || w.pitch->near[i(by)][i(t.side)][0].player != me) return false;
  if (role(man) <= Role::defensive_midfielder || rank(w.kept->goal(up).along, man) > 2 || runs(man) || std::popcount(beside_ball_line()) > 1) return false;
  const Vec3 &p = his(man), &at = w.place(by);
  if (ahead(at, p, -7.0f) || along(man) > pitch.penalty_area_x * 0.5f || up * at.x > pitch.penalty_area_x * 0.6f) return false;
  return !beyond(man, -10.0f) && runs_now() <= 2;
}
bool SpacePlaces::looser_ball(int man) const {
  const int32_t by = w.at_ball;
  if (role(man) <= Role::defensive_midfielder || is_player(t.holder) || !is_player(by) || rank(w.kept->goal(up).along, man) > 2) return false;
  const Vec3& p = his(man);
  return along(man) <= pitch.penalty_area_x - 8.0f && !ahead(ball, p, -10.0f) && ahead(t.lines[i(1 - t.side)].back, ball.x, 10.0f) && !ahead(w.place(by), p, 6.0f);
}
bool SpacePlaces::free_on_wing(int man) const {
  if (t.instructions[2] != 0 && !t.told(1)) return false;
  return pitch.penalty_area_half_width - 3.0f <= std::fabs(his(man).z) && !opponents_near(mine(man), 2.0f) && !guarded(mine(man), up_way, 90.0f, 15.0f, true);
}

// Who ends his run for him.

bool SpacePlaces::takes_over_near(int man, float worth, const Vec3& to, uint32_t& ends) const {
  if (worth < 50.0f) return false;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || n == man || task(n) != Run::chance || a.run_worth[i(n)] > 60.0f || a.run_worth[i(n)] > worth || apart(to, run_end(n)) > 10.0f) continue;
    ends |= 1U << n;
    return true;
  }
  return false;
}
// He has run for a moment, and nothing holds him in it.
SpacePlaces::Runner SpacePlaces::may_be_relieved(int n, int man) const {
  constexpr int32_t kComesOut = 25;          // RunMan::stage
  if (!on_pitch(n) || n == man || task(n) != Run::chance || way_lasts(n) < w.frames(0.2f)) return Runner::no;
  if (s.men[i(n)].stage == kComesOut) return Runner::stops_all;
  return c.players[i(mine(n))].flag_3 || std::abs(m.frame - b.broke_away[i(n)]) < w.frames(0.5f) || through_for(n, true) ? Runner::no : Runner::yes;
}
// His run does not look good any more.
bool SpacePlaces::has_poor_run(int n) const {
  const Vec3& q = his(n);
  return a.run_worth[i(n)] < 20.0f || beyond(n, -3.5f) || std::fabs(q.z) > 12.0f || level_squared(q, ball) > 144.0f || !ahead(ball, q, -7.0f) || way_lasts(n) > w.frames(1.0f) || guarded(mine(n), up_way, 40.0f, 10.0f, false);
}
bool SpacePlaces::takes_over_worse(int man, float worth, const Vec3& to, uint32_t& ends) const {
  const int32_t by = own_at_ball();
  if ((worth < 70.0f && task(man) != Run::pulls_away) || !is_player(by)) return false;
  const Vec3 &at = w.place(by), &p = his(man);
  const float way = direction(at, to);
  if (std::fabs(turn(w.on_pitch(by).facing, way)) > 90.0f && std::fabs(turn(direction(at, c.looks_at[i(by)]), way)) > 90.0f) {
    constexpr int32_t kShields = 7;          // a kind of action (open)
    const int32_t action = w.walker(by).action;
    if ((!match::runs_with_ball(action) && action != kShields) || std::fabs(turn(way, m.players[i(by)].wants_to)) > 100.0f) return false;
  }
  const bool behind = !beyond(man, -10.0f) && !ahead(ball, p, -3.0f);
  for (int n = 0; n < kShapeMen; ++n) {
    const Runner he = may_be_relieved(n, man);
    if (he == Runner::stops_all) return false;
    if (he == Runner::no || (behind && along(n) > up * p.x) || a.run_worth[i(n)] > 55.0f || !has_poor_run(n) || a.run_worth[i(n)] > worth) continue;
    ends |= 1U << n;
    return true;
  }
  return false;
}
bool SpacePlaces::takes_over_in_middle(int man, const Vec3& to, uint32_t& ends) const {
  const int32_t by = own_at_ball();
  if (!is_player(by) || std::fabs(to.z) > pitch.goal_area_half_width + 2.0f || sign(to.z - ball.z) != sign(0.0f - ball.z) || ball_up() < 15.0f) return false;
  if (std::fabs(turn(w.on_pitch(by).facing, direction(w.place(by), to))) > 60.0f) return false;
  const Vec3& p = his(man);
  const bool behind = !beyond(man, -10.0f) && !ahead(ball, p, -3.0f);
  for (int n = 0; n < kShapeMen; ++n) {
    const Runner he = may_be_relieved(n, man);
    if (he == Runner::stops_all) return false;
    if (he == Runner::no || apart(p, his(n)) < 7.0f || (behind && along(n) > up * p.x) || a.run_worth[i(n)] > 55.0f || !has_poor_run(n)) continue;
    ends |= 1U << n;
    return true;
  }
  return false;
}
bool SpacePlaces::takes_over_wing(int man, float worth, const Vec3& to, uint32_t& ends) const {
  const float wing = pitch.penalty_area_half_width;
  if (worth < 10.0f || std::fabs(his(man).z) > wing || std::fabs(to.z) > pitch.goal_area_half_width) return false;
  for (int n = 0; n < kShapeMen; ++n) {
    const Runner he = may_be_relieved(n, man);
    if (he == Runner::stops_all && !c.players[i(mine(n))].flag_3 && std::abs(m.frame - b.broke_away[i(n)]) >= w.frames(0.5f)) return false;
    if (he != Runner::yes || wing > std::fabs(his(n).z) || wing > std::fabs(run_end(man).z)) continue;       // the original asks where he runs himself
    ends |= 1U << n;
    return true;
  }
  return false;
}

Vec3 SpacePlaces::wanted_place(int man) const {
  const Vec3 then = soon(man, 0.5f);
  const float half = pitch.goal_area_half_width, wide = std::fabs(then.z), side = sign(then.z);
  Vec3 to{their_line(), 0.0f, 0.0f};
  switch (task(man) == Run::chance ? manner(man, 4) : 0) {
    case 0: {
      to.z = then.z;
      const Vec3& p = his(man);
      const bool goes_in = pitch.penalty_area_half_width > std::fabs(p.z) || zone(p) == 0;      // 0x1405A09E0
      if (goes_in && !free_on_wing(man)) go(to, wrapped_degrees(wrapped_degrees(w.kept->goal(up).from[i(mine(man))] + 180.0f)), 5.0f);
      break;
    }
    case 1: {
      const float least = std::min(wide, half);
      to.z = half > wide ? then.z : between(0.0f, side * least, ramp_up(wide, half, least + 6.0f) * 100.0f);
      break;
    }
    case 2: to.z = side * (pitch.half_width - 10.0f); break;
    case 3: to.z = side * (half + 6.5f); break;
    case 4: {
      const float to_side = std::bit_cast<float>(manner(man, 24)), edge = pitch.half_width - 8.0f, z = his(man).z;
      to.z = to_side * 8.0f + ball.z;
      if (std::fabs(to.z) > edge) to.z = edge * sign(to.z);
      if (sign(z - ball.z) == to_side && std::fabs(z) > edge) to.z = z;
      break;
    }
    default: break;
  }
  return inside_pitch(to, then, pitch, 0.0f);
}

bool SpacePlaces::lane_near(int man, const Vec3& place, int32_t most, int lanes, bool any_way, Vec3& to) const {
  const Vec3& p = his(man);
  const int middle = strip_of(pitch, place.z), first = std::max(middle - lanes, 0), last = std::min(middle + lanes, kStrips - 1);
  const bool going = runs(man);
  const float theirs = their_line();
  bool found = false;
  int best = 0;
  int32_t freest = 0;
  float nearest = 100.0f;
  for (int k = first; k <= last; ++k) {
    const Vec3 at{theirs, 0.0f, lane_z(k)};
    int32_t free = their_strip(k);
    if (free < kFreeLane && (steps_up(man, at, going, false, false, false) || goes_straight_on(man, at) || only_ball_man_near(man, at) || beats_cover(man, at) || leaves_behind(man, at) || beside_goal_man(at) || comes_first_there(man, at))) free = kFreeLane;
    free = std::min(free, most);
    if (!any_way && std::fabs(turn(w.on_pitch(mine(man)).facing, direction(p, at))) > 45.0f) continue;
    const float aside = std::fabs(at.z - place.z);
    if (free > freest || (free == freest && nearest > aside)) best = k, freest = free, nearest = aside;
    found = true;
  }
  if (found) to.x = theirs, to.z = lane_z(best);
  return found;
}

// The lanes on which one of the others stands nearer than he comes to the place.
uint64_t SpacePlaces::blocked_lanes(int man, float x, int first, int last, bool again) const {
  const Vec3& p = his(man);
  uint64_t out = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n), does = t.others[i(n)].task;
    if (!w.on_pitch(q).takes_part || does == Task::to_ball) continue;
    if (const int32_t whom = w.followed[i(n)]; does == Task::marks && is_player(whom) && whom != mine(man) && (runs(whom % kShapeMen) || beyond(whom % kShapeMen, -6.5f))) continue;
    for (int k = first; k <= last; ++k) {
      const Vec3 at{x, 0.0f, lane_z(k)};
      if (again && goes_to_ball_side(at)) continue;
      const float far = level(at, p), room = (ramp_down(off_up(direction(p, at)), 55.0f, 88.0f) * 0.4f + 0.6f) * 7.0f;
      if ((room <= far ? square(far - room) : 0.0f) > level_squared(at, w.place(q))) out |= uint64_t{1} << k;
    }
  }
  return out;
}

bool SpacePlaces::best_lane(int man, int32_t reach, bool replaces, uint32_t& ends, Vec3& to) const {
  constexpr int kLanesAside = 8;
  const int32_t me = mine(man);
  const Vec3& p = his(man);
  const Vec3 then = soon(man, 0.3f), wanted = wanted_place(man);
  float x = line_at_pass(man);
  if (up * then.x >= up * x) x = up * 0.2f + then.x;
  const int middle = strip_of(pitch, wanted.z), first = std::max(middle - kLanesAside, 0), last = std::min(middle + kLanesAside, kStrips - 1);

  const float edge = pitch.penalty_area_x, half = pitch.goal_area_half_width, from_goal = wrapped_degrees(w.kept->goal(up).from[i(me)] + 180.0f);
  const SpaceLimits his_limits = limits(man);
  const bool winger = wide_forward(man), going = runs(man), around_marker = sees_way_past(man);
  const Vec3 marker = around_marker ? w.place(follower(man)) : Vec3{};
  const bool to_goal_counts = winger || w.kept->goal(up).squared[i(me)] < 900.0f || (a.crowd.known && (a.crowd.men >> man & 1U) != 0) || a.crowd.beside[0] == me || a.crowd.beside[1] == me;
  const bool on_his_way = going && !runs_home(man) && across(w.expected(me)) > kmh(3.0f) && way_lasts(man) > w.frames(0.1f) && w.walker(me).action != 3;
  const float moves = w.moves_to(me);

  SpaceFlags flags{.clear = w.side_within(1 - t.side, ball, 7.0f, 0) == 0, .from_outside = ball_from_outside(man), .quick = quick_counter(), .behind_marker = past_marker(man), .many = many_allowed(man)};
  for (int n = 0; n < kShapeMen && !flags.covered; ++n) flags.covered = in_role(n) && cuts_way(ball, then, then, w.place(other(n)), kPassSpeed, t.rate) >= 0.0f;
  const bool past = flags.behind_marker, again = runs_again(man), beside = beside_toucher(man), roams = roams_near_ball(man);
  const float beside_ball = ramp_up(ball_up(), edge - 25.0f, edge - 5.0f) * 8.0f + 8.0f;
  const bool called = (wish(1) > 0 || wish(2) > 0) && beyond(man, role(man) >= Role::side_midfielder ? -12.0f : -7.0f);
  const bool bold = is_free_forward(man) || has_style(man, 9) || s.chance_to_attack == 2 || going || flags.quick || called;
  const uint64_t blocked = (!flags.many && !looser_ball(man) && !past && !called) || a.crowd.known ? blocked_lanes(man, x, first, last, again) : 0;

  bool found = false;
  Vec3 best;
  uint8_t freest = 0;                        // the original keeps the low byte
  int32_t most_worth = -10000;
  float least_crowded = 10000.0f, nearest = 100.0f;
  for (int k = first; k <= last; ++k) {
    if ((blocked >> k & 1U) != 0) continue;
    const Vec3 at{x, 0.0f, lane_z(k)};
    const float way = direction(then, at);
    flags.again = again && goes_to_ball_side(at);
    if (on_his_way && !past && !flags.again && std::fabs(turn(moves, way)) > 130.0f) continue;
    if (s.idea_side != 3 && third_of(at) == s.idea_side) continue;

    int16_t free = static_cast<int16_t>(their_strip(k));
    bool at_goal = false;
    if (free < kFreeLane && beside && !past && close_to_toucher(man, at)) free = kFreeLane;
    else if (free < kFreeLane && (steps_up(man, at, going, beside, roams, past) || goes_straight_on(man, at) || only_ball_man_near(man, at) || beats_cover(man, at) || leaves_behind(man, at))) free = kFreeLane;
    else if (at_goal = free < kFreeLane && beside_goal_man(at); at_goal) free = kFreeLane;
    else if ((free < kFreeLane && comes_first_there(man, at)) || splits_defence(man, at) || followers_drawn_off(man, at)) free = kFreeLane;
    if (const float aside = apart(at, marker); around_marker && aside > 2.0f && apart(marker, ball) > apart(at, ball) && half > std::fabs(at.z))
      free = static_cast<int16_t>(static_cast<int>((aside < 5.0f ? (aside - 2.0f) / 3.0f : 1.0f) * 50.0f) + 100 + free);
    if ((!wanted_by_holder(man, at) && free < reach) || !fits_manner(man, at)) continue;
    flags.shut = flags.contested = false;
    look_at_pass(look(man, at, 0), his_limits.least, flags);
    if (!bold && !at_goal && !neighbours_free(man, k, reach, flags.shut)) continue;

    if (to_goal_counts && off_up(way) < 65.0f) {
      const float off = std::fabs(turn(from_goal, way)), goal_x = up * pitch.goal_area_x;
      float towards = off <= 0.0f ? 1.0f : off >= 35.0f ? 0.0f : (off - 35.0f) / -35.0f;
      if (towards < 1.0f && !ahead(goal_x, then.x, 0.0f)) {
        Vec3 end = then;
        go(end, way, 100.0f);
        if (const std::optional<Vec3> meets = ways_cross(then, end, {goal_x, 0.0f, 1000.0f}, {goal_x, 0.0f, -1000.0f}); meets && half + 1.5f > std::fabs(meets->z)) towards = 1.0f;
      }
      free = static_cast<int16_t>(static_cast<int>((towards * 0.3f) * static_cast<float>(free)) + free);
    }
    const float from_him = direction(p, at);
    int penalty = guarded(me, from_him, 20.0f, 12.0f, true) ? -50 : guarded(me, from_him, 40.0f, 12.0f, true) ? -25 : 0;
    for (size_t j = 0; j < 3; ++j) {         // one of the nearest three stands on the way
      const Neighbour& near = w.pitch->near[i(me)][i(1 - t.side)][j];
      if (!is_player(near.player)) continue;
      if (near.distance_squared > 225.0f) break;
      const Vec3& q = w.place(near.player);
      if (apart(q, at) > 3.0f || std::fabs(turn(way, direction(then, q))) > 90.0f) continue;
      if (const std::optional<Vec3> foot = foot_on(p, at, q); foot && level_squared(q, *foot) < 1.0f) penalty = std::min(penalty, -50);
    }
    free = static_cast<int16_t>(free + penalty);
    if (flags.again && beside_ball > apart(ball, at)) free = static_cast<int16_t>(std::min(free - 80, 90));
    if (std::fabs(at.z) > 14.0f) free = static_cast<int16_t>(static_cast<int>(static_cast<float>(free) - (ramp_up(ball_up(), 10.0f, edge) * 50.0f) * ramp_up(apart(ball, at), 15.0f, 30.0f)));
    if (going && ends_offside(man, at)) free = static_cast<int16_t>(free - 50);

    const float aside = apart(wanted, at), worth_now = worth(man, at);
    if (!worth_going(man, worth_now)) continue;
    const int32_t lane_worth = a.lane_worth[i(man)][i(k)];
    if (lane_worth < 45 && !takes_over_near(man, worth_now, at, ends)) continue;
    if (replaces && !takes_over_worse(man, worth_now, at, ends) && !takes_over_in_middle(man, at, ends) && !takes_over_wing(man, worth_now, at, ends)) continue;
    if (lane_worth < most_worth || free < freest) continue;
    std::optional<float> crowd;
    if (free == freest) {
      if (const float here = crowded(at); aside < 5.0f && least_crowded > here) crowd = here;
      else if (aside > nearest && !going) continue;
      if (!keeps_direction(man, at, best) || !keeps_side(man, at, best)) continue;
      if (past) {
        const float side = side_of(way);
        if (side == side_of(moves) && side_of(direction(then, best)) != side) continue;
      }
    }
    if (!may_run(look(man, at, static_cast<int32_t>(worth_now)), his_limits, flags)) continue;
    most_worth = lane_worth, best = at, nearest = aside, freest = static_cast<uint8_t>(free), found = true;
    if (crowd) least_crowded = *crowd;
    else if (aside < 5.0f) least_crowded = crowded(at);
  }
  if (found) to = best;
  return found;
}

}  // namespace pes::match
