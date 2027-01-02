// A run into a free room: past whoever looks after him, between two of the others, and to the other side of the ball.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "math/ramp.h"
#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/player_move_rules.h"
#include "match/shape_turnover.h"
#include "match/space_places.h"
#include "match/team_tasks.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr float kSlowPass = 18.0555572509766f, kPressedPass = 19.4444446563721f;       // metres in a second: 65 and 70 km/h

Vec3 gone(Vec3 from, float way, float metres) {
  go(from, wrapped_degrees(way), metres);
  return from;
}
}  // namespace

bool SpacePlaces::past_marker_place(int man, Vec3& to) const {
  const int32_t me = mine(man), by = t.holder;
  const Vec3& p = his(man);
  const float x = along(man), edge = pitch.penalty_area_x, wide = std::fabs(p.z);
  if (edge - 15.0f > x || x > edge + 2.0f || (pitch.penalty_area_half_width - 5.0f > wide && (pitch.goal_area_half_width > wide || apart(p, ball) < 12.0f))) return false;
  if ((!beyond(man, -6.5f) && edge - 8.5f > x) || beyond(man, 0.0f) || std::fabs(p.x - ball.x) > 15.0f || std::fabs(ball.z) > wide || apart(p, ball) > 30.0f || !ahead(p, ball, 3.0f) || level_squared(p, ball) > 900.0f) return false;
  int32_t marker = follower(man);
  if (!is_player(marker)) marker = w.pitch->near[i(me)][i(1 - t.side)][0].player;
  if (!is_player(marker)) return false;
  const Vec3& q = w.place(marker);
  if (std::fabs(q.z) > wide || apart(p, q) > 10.0f || (x > up * q.x && std::fabs(p.x - q.x) > 1.0f)) return false;
  if (off_up(w.on_pitch(marker).facing) <= 90.0f && (kmh(15.0f) > across(w.expected(marker)) || off_up(w.moves_to(marker)) < 55.0f)) return false;
  if (!is_player(by)) return false;
  const float x_line = line_at_pass(man);
  if (x > up * x_line) return false;

  const float side = sign(ball.z - p.z);
  float from_x = up * 5.0f + x_line;
  if (std::fabs(p.x - from_x) > 8.5f) from_x = up * 8.5f + p.x;
  if (up * x_line > up * from_x) from_x = x_line;
  std::vector<Keyed> by_way;
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part) by_way.push_back({other(n), off_up(direction(ball, w.place(other(n))))});
  sort_by_key(by_way);
  by_way.resize(std::min<size_t>(by_way.size(), 3));

  const Vec3 goal{up * pitch.goal.line, 0.0f, 0.0f};
  const float to_marker = wrapped_degrees(w.pitch->bearing[i(me)][i(marker)]), least = static_cast<float>(w.frames(1.0f));
  // One of the three who stand most before the ball comes to the pass: how many frames before it, or 0 if that is nobody.
  const auto comes_to_pass = [&](const Vec3& end, float pass, float speed) {
    int32_t first = 0;
    for (const Keyed& each : by_way) {
      const Vec3& at = w.place(each.man);
      const std::optional<Vec3> meets = crossing(gone(at, wrapped_degrees(pass) + 90.0f, 200.0f), gone(at, wrapped_degrees(pass) + -90.0f, 200.0f), ball, end);
      if (!meets) continue;
      const float aside = apart(p, ball);
      if (apart(at, ball) > aside && aside > apart(*meets, ball) && in_fan(p, at, direction(at, *meets), 60.0f, 20.0f, 0.0f)) continue;
      first = std::max(first, -runs_there(each.man, *meets) - static_cast<int32_t>((level(ball, *meets) / speed) * -1.1f));
    }
    return first;
  };
  std::optional<Vec3> best;
  float most = 0.0f;
  for (int k = 0; k < 9; ++k) {
    const Vec3 at = [&] {
      Vec3 out{from_x, 0.0f, side + q.z};
      for (int n = 0; n < k / 3; ++n) out.x += up * 4.0f;
      for (int n = 0; n < k % 3; ++n) out.z += side * 3.5f;
      return out;
    }();
    const float way = direction(p, at), pass = direction(ball, at), far = level(ball, at);
    if (std::fabs(turn(way, to_marker)) < 5.0f || off_up(way) < 32.0f || std::fabs(turn(w.on_pitch(me).facing, way)) > 135.0f || !b.ways.at(pass) || std::fabs(turn(w.on_pitch(by).facing, pass)) > 90.0f) continue;
    const Vec3 end = gone(p, way, 200.0f);
    const std::optional<Vec3> on_line = ways_cross(p, end, {x_line, 0.0f, 1000.0f}, {x_line, 0.0f, -1000.0f});
    if (!on_line || is_taken(man, *on_line, true, true)) continue;
    const std::optional<Vec3> beside_him = ways_cross(p, end, {q.x, 0.0f, 1000.0f}, {q.x, 0.0f, -1000.0f});
    if (!beside_him || std::fabs(q.z) > std::fabs(beside_him->z) || (wish(1) <= 0 && far > 14.0f)) continue;
    const float speed = far / static_cast<float>(runs_there(man, at));
    const int32_t cut = comes_to_pass(at, pass, speed), ahead_of_him = runs_there(man, at) - runs_there(marker, at);
    const float points = ramp_down(level(goal, at), 15.0f, 60.0f) * 100.0f + square(ramp_down(static_cast<float>(ahead_of_him), least * -0.2f, static_cast<float>(w.frames(0.4f)))) * 100.0f -
                         ramp_up(static_cast<float>(cut), least * -0.5f, 0.0f) * 100.0f;
    if (points > most || (points == most && best && up * at.x > up * best->x)) best = at, most = points;
  }
  if (!best) return false;
  to = ways_cross(p, gone(p, direction(p, *best), 200.0f), {x_line, 0.0f, 1000.0f}, {x_line, 0.0f, -1000.0f}).value_or(*best);
  return true;
}

// Between the two of the others who stand nearest to the ball on its two sides, past the nearer of them.
bool SpacePlaces::gap_place(int man, Vec3& to) const {
  const int32_t me = mine(man), by = t.holder;
  const Vec3& p = his(man);
  Vec3 from = ball;
  if (!ahead(from, p, 2.0f) || apart(p, from) < 8.0f || (zone(p) != 0 && level_squared(p, from) < 144.0f) || !is_player(by)) return false;
  if (whole(w.expected(by)) > w.metres_at(32.7f)) from = gone(from, w.moves_to(by), 2.5f);
  const float theirs = their_line();
  if (!ahead(theirs, p.x, -10.0f) || (!ahead(theirs, p.x, -6.0f) && std::fabs(p.z) > pitch.penalty_area_half_width && !guarded(me, up_way, 70.0f, 30.0f, true))) return false;

  const int32_t last = ordered_others(w.kept->goal(up).along)[0];
  std::array<float, 2> least{1000.0f, 1000.0f};
  std::array<Vec3, 2> beside{};              // at +z and at -z of the ball
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n);
    const Vec3& at = w.place(q);
    if (!w.on_pitch(q).takes_part || q == last || !ahead(theirs, at.x, -5.0f) || !ahead(from, at, 0.0f)) continue;
    const size_t which = sign(at.z - from.z) > 0.0f ? 0 : 1;
    if (const float aside = apart(at, from); least[which] > aside) least[which] = aside, beside[which] = at;
  }
  const auto& [right, left] = beside;
  if (least[0] >= 500.0f || least[1] >= 500.0f || std::fabs(right.z - left.z) < 6.0f || (right.z > p.z && p.z > left.z)) return false;
  const Vec3& edge = apart(p, left) <= apart(p, right) ? left : right;
  if (level_squared(p, edge) > 49.0f) return false;
  const float high = std::max(p.z, edge.z), low = std::min(p.z, edge.z);
  for (int n = 0; n < kShapeMen; ++n) {      // nobody else stands between the two
    const Vec3& at = w.place(other(n));
    if (w.on_pitch(other(n)).takes_part && apart(edge, at) >= 1.0f && ahead(p, at, 0.0f) && at.z <= high && low <= at.z) return false;
  }
  if (std::fabs(high) >= pitch.half_width || std::fabs(low) >= pitch.half_width) return false;
  const int first = strip_of(pitch, high), end = strip_of(pitch, low);
  if (first == end) return false;

  const float past_edge = direction(from, edge), limit = off_up(past_edge) - 1.0f;
  const auto cut_off = [&](const Vec3& meets) {
    for (int n = 0; n < kShapeMen; ++n)
      if (in_role(n) && cuts_way(from, meets, p, w.place(other(n)), kPressedPass, t.rate, false) >= 0.0f) return true;
    return false;
  };
  bool found = false;
  float nearest = 10000.0f;
  for (int k = first; k <= end; ++k) {
    const Vec3 at{theirs, 0.0f, lane_z(k)};
    const float aside = apart(edge, at), way = direction(p, at);
    if (aside < 1.0f || aside > 3.0f || off_up(way) < 42.0f || !may_cross_over(man, at, true)) continue;
    const Vec3 his_end = gone(p, way, 100.0f);
    for (float pass = up_way; std::fabs(turn(up_way, pass)) < limit; pass = turned_towards(pass, past_edge, 3.0f)) {
      if (std::fabs(turn(w.on_pitch(by).facing, pass)) > 65.0f) continue;
      const std::optional<Vec3> meets = ways_cross(from, gone({}, pass, 100.0f), p, his_end);      // the original lets the pass end at a place that it counts from the middle of the pitch
      if (!meets || ahead(theirs, meets->x, 12.0f) || ahead(up * pitch.goal.line, meets->x, -3.0f) || (wish(1) <= 0 && level_squared(from, *meets) > 196.0f) || cut_off(*meets)) continue;
      if (const float far = level_squared(p, at); nearest > far) nearest = far, to = at, found = true;
      break;
    }
  }
  return found;
}

bool SpacePlaces::can_be_played(const Vec3& to) const {
  if (!is_player(t.holder)) return false;
  return (is_free_kick() || std::fabs(turn(w.on_pitch(t.holder).facing, direction(ball, to))) <= 90.0f) && level_squared(ball, to) <= 784.0f;
}
// Nobody is there or on his way to it, he does not run into the man with the ball, and that one can play it there.
bool SpacePlaces::may_cross_over(int man, const Vec3& to, bool others_too) const {
  return !is_taken(man, to, others_too, true) && !near_holder(to) && !crosses_holder(w, man, to, w.walker(mine(man)).pace, 0.0f) && keeps_from_runs(look(man, to, 0), {}) && can_be_played(to);
}

bool SpacePlaces::beside_ball_place(int man, const BesideBall& how, Vec3& to) const {
  constexpr float kOutOfReach = 12.25f;      // squared metres from the way of the pass
  const int32_t me = mine(man);
  const Vec3& p = his(man);
  const Vec3 then = soon(man, 0.5f);
  const float theirs = their_line(), moves = w.moves_to(me);
  const bool fast = off_up(moves) < 100.0f && whole(w.expected(me)) > w.metres_at(22.5f) * 0.8f;
  SpaceFlags flags;
  for (int n = 0; n < kShapeMen && !flags.covered; ++n) flags.covered = in_role(n) && cuts_way(ball, p, p, w.place(other(n)), kSlowPass, t.rate) >= 0.0f;

  bool found = false, clear = false;
  float most_room = 0.0f, nearest = 10000.0f;
  const int first = strip_of(pitch, ball.z + how.aside), last = strip_of(pitch, ball.z + -how.aside);
  for (int k = first; k <= last; ++k) {
    const Vec3 at{theirs, 0.0f, lane_z(k)};
    const float aside = apart(p, at), way = direction(then, at);
    if (std::fabs(at.z) > how.half || !same_way(p, ball, at) || (off_up(way) < 45.0f && aside < how.from_him) || (fast && std::fabs(turn(way, moves)) > 75.0f) || aside < 7.5f || aside > how.most) continue;
    if ((!how.any_side && same_way(ball, at, p)) || (how.needs_room && a.lane_worth[i(man)][i(k)] < 50) || !may_cross_over(man, at, false)) continue;
    const float far = level(p, at);
    if (w.count_in_fan(t.side, p, direction(p, at), 50.0f, far + 5.5f, 0.0f, true) != 0 || (how.near_only && far * far > level_squared(ball, at))) continue;
    if (w.side_within(t.side, at, 7.5f, 0) > (in_fan(p, at, 0.0f, 360.0f, 7.5f, 0.0f) ? 1 : 0)) continue;
    float room = 10000.0f, near = 1000.0f;   // of the one who is nearest to the way of the pass, and to its end
    bool cut = false;
    for (int n = 0; n < kShapeMen && !cut; ++n) {
      if (!in_role(n)) continue;
      const Vec3& q = w.place(other(n));
      const std::optional<Vec3> foot = foot_on(ball, at, q);
      near = std::min(level_squared(q, at), near), room = std::min(foot ? level_squared(q, *foot) : 1000.0f, room);
      cut = cuts_way(ball, at, p, q, kPressedPass, t.rate) >= 0.0f;
    }
    if (cut || (how.needs_room && square(far - 2.0f) > near) || !first_on_side(look(man, at, 0), {}) || !before_holder(look(man, at, 0), flags)) continue;
    const float from_ball = apart(ball, at);
    if (room <= kOutOfReach ? clear || room <= most_room : nearest <= from_ball) continue;
    if (room <= kOutOfReach) most_room = room;
    else clear = true;
    nearest = from_ball, to = at, found = true;
  }
  return found;
}
bool SpacePlaces::across_ball(int man, Vec3& to) const {
  const Vec3& p = his(man);
  const float wide = std::fabs(ball.z), wing = pitch.penalty_area_half_width, aside = apart(p, ball), off = off_up(direction(ball, p));
  if (!is_player(t.holder) || ball_up() > pitch.penalty_area_x - 12.0f || (wide > wing && (std::fabs(p.z) > wide || aside > 7.5f)) || !ahead(ball, p, 10.0f)) return false;
  if (aside > 12.0f || aside < 2.0f || off > 45.0f || (std::fabs(p.z) > wing && off < 25.0f) || std::fabs(ball.x - their_line()) > 20.0f) return false;
  BesideBall how{.aside = 7.0f, .needs_room = true};
  if (has_style(man, 2) || has_style(man, 3)) how.half = pitch.goal_area_half_width;
  return beside_ball_place(man, how, to);
}
bool SpacePlaces::across_wing(int man, Vec3& to) const {
  int32_t by = t.holder;
  if (!is_player(by)) {
    by = t.receiver;
    if (!is_player(by) || w.kept->squared[i(by)] > 25.0f) return false;
  }
  const Role plays_now = role(man);
  const bool forward = plays_now == Role::centre_forward;
  if ((plays_now <= Role::defensive_midfielder && plays_now != Role::full_back) || (t.told(7) && forward) || (plays(1, man) && !leads(1, man)) || (plays(7, man) && has_style(man, 9)) || has_style(man, 5)) return false;
  if (forward && !t.told(5) && (has_style(man, 2) || has_style(man, 3))) return false;
  if ((plays_now == Role::centre_midfielder || plays_now == Role::attacking_midfielder) && !has_style(man, 9) && !has_style(man, 10)) return false;

  const Vec3& p = his(man);
  const float edge = pitch.penalty_area_x, wing = pitch.penalty_area_half_width, x = along(man), wide = std::fabs(ball.z), aside = apart(p, ball);
  const bool drops = has_style(man, 1);
  if (forward && !drops) {
    if (lone_forward(man) && x > edge - 10.0f && ((ball_up() > edge - 18.0f && wide > wing) || (aside > 12.0f && wing - 2.5f > std::fabs(p.z)))) return false;
    const int men = before.row(Phase::attacking, ShapeRow::attack).men;
    if (t.instructions[3] == 0 && (aside > 12.0f || (men != 2 && std::fabs(before.formation[0][i(man)].z - ball.z) > 12.0f))) return false;
    if (men > 2 && !outermost_of_row(t, before, man, false) && x > edge - 15.0f) return false;
  }
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || n == man || mine(n) == by) continue;
    const Vec3& q = his(n);
    // The original compares a side with a square here, so that this is hardly ever so.
    if (is_run(task(n)) && std::fabs(p.x - q.x) < 10.0f && apart(p, q) < 8.0f && std::fabs(q.z) > std::fabs(p.z) && sign(p.z) == q.z * q.z) return false;
    if (same_half(q, ball) && std::fabs(q.z) > wing) return false;
    if (task(n) == Run::chance && manner(n, 0) == 3) return false;
    if (task(n) != Run::chance && task(n) != Run::second_line) continue;
    if (const Vec3 end = run_end(n); same_half(end, ball) && std::fabs(end.z) > wing) return false;
  }
  const bool free_kick = is_free_kick();
  float room = free_kick ? 7.0f : 11.0f;
  if (guarded(by, up_way, 70.0f, 3.5f, true) && (off_up(w.moves_to(by)) > 50.0f || w.metres_at(22.5f) > across(w.expected(by)))) room = 5.0f;
  if (ball_up() > edge - room || (wide > wing && std::fabs(p.z) > wide) || !ahead(ball, p, -5.0f) || aside > 24.0f || (!free_kick && aside < 6.0f)) return false;
  if (std::fabs(p.z) > wing && off_up(direction(ball, p)) < 25.0f) return false;
  BesideBall how{.aside = 10.0f, .from_him = 10.0f, .any_side = wide >= 27.0f, .near_only = !guarded(by, up_way, 80.0f, 8.5f, true)};
  if (how.near_only && !ahead(ball, p, 5.0f)) return false;
  if (b.in_front[i(man)] && !outermost_of_row(t, before, man, true) && !drops) how.most = 17.0f;
  return beside_ball_place(man, how, to);
}

}  // namespace pes::match
