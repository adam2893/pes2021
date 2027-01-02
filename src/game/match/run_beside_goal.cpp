// Somebody runs to a free place beside the goal while the man with the ball is at the goal line, or close to it. Source: PES2021.exe 1.01.00, 0x14061C120 and what it calls; the names are probable.
#include <cmath>

#include "math/ramp.h"
#include "match/run_to_cross.h"
#include "match/shape_helpers.h"
#include "match/shape_turnover.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
float speed_of(const Vec3& step) { return std::sqrt(step.z * step.z + step.x * step.x); }
}  // namespace

// Somebody of a side will be there in so many frames, if he goes on as he does; `left_out`: a man who does not count, and another one. 0x14061B3A0
bool CrossRuns::in_sector(int side, const Vec3& from, float metres, float way, float width, int32_t frames, int left_out, int and_this) const {
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == left_out || n == and_this) continue;
    const PitchPlayer& he = r.w.on_pitch(side * kShapeMen + n);          // also whoever is not on the pitch: a fault of the original
    const Vec3 at{static_cast<float>(frames) * he.velocity.x + he.position.x, 0.0f, static_cast<float>(frames) * he.velocity.z + he.position.z};
    if (level_squared(from, at) <= metres * metres && std::fabs(turn(way, direction(from, at))) <= width * 0.5f) return true;
  }
  return false;
}

// 0x1406177B0: he is no target for a high ball, or cannot be one where he is.
bool CrossRuns::needs_ground_ball(int man) const {
  if (!r.strong_in_air(man)) return true;
  const Vec3& p = r.his(man);
  if (level_squared(p, r.t.ball) > 225.0f) return false;
  if (r.up * p.x > r.t.pitch.penalty_mark_x && (r.w.metres_at(32.7f) > speed_of(r.w.expected(r.mine(man))) || std::fabs(turn(r.w.up_way(), r.w.moves_to(r.mine(man)))) > 95.0f)) return true;
  int before_him = 0;
  for (const int n : r.ordered(r.w.kept->goal(r.up).along)) {
    if (n == kNone || n == man) return false;
    if (std::fabs(r.his(n).z) <= r.t.pitch.goal_area_half_width + 2.0f && ++before_him >= 2) return true;
  }
  return false;
}

// The place of a free room to which he would go; nothing when it is not for him. 0x140619F30
std::optional<Vec3> CrossRuns::place_in(const FreeRoom& room, int man) const {
  const PitchMeasures& pitch = r.t.pitch;
  const float up = r.up, line = (pitch.penalty_area_x - 1.0f) * up, x = r.his(man).x;
  Vec3 at = room.middle;
  if (line > room.middle.x * up) {
    if (std::fabs(room.middle.x - line) > room.length * 0.5f) return {};
    at.x = line;
  }
  if (x * up > at.x * up && std::fabs(at.x - x) > 5.0f) {                  // not far back
    const float back = x - up * 5.0f;
    if (std::fabs(room.middle.x - back) > room.length * 0.5f) return {};
    at.x = back;
  }
  const float half = r.beside_ball(at) ? pitch.goal_area_half_width - 2.0f : pitch.goal_area_half_width;
  if (std::fabs(at.z) > half) {
    if (half - std::fabs(room.middle.z) > room.width * 0.5f) return {};    // without the absolute value of the difference, as in the original
    at.z = sign(at.z) * half;
  }
  return at;
}

// 0x14061A400: near the goal, and before it.
float CrossRuns::worth_of(const Vec3& place) const {
  const Vec3 goal{r.up * r.t.pitch.goal.line, 0.0f, 0.0f};
  const float near = ramp_down(level(place, goal), 12.0f, 26.0f) * 100.0f + 0.0f;
  return ramp_down(std::fabs(turn(r.w.home_way(), direction(goal, place))), 25.0f, 45.0f) * 100.0f + near;
}

// 0x1406192D0
std::optional<Vec3> CrossRuns::place_beside_goal(int man) const {
  const PitchMeasures& pitch = r.t.pitch;
  const Vec3 &p = r.his(man), &ball = r.t.ball;
  const int32_t he = r.mine(man), other = 1 - r.t.side;
  const float up = r.up, attack = r.w.up_way(), to_goal = wrapped_degrees(r.w.kept->goal(up).from[i(he)] + 180.0f), to_ball = direction(p, ball);
  // Somebody whom a play sends to the goal does not count, nor does whoever looks after him.
  const int sent = RunRules::is_player(r.s.at_goal.player) ? r.s.at_goal.player % kShapeMen : kNone;
  const int32_t guard = sent == kNone ? kNone : r.follower(sent);
  const bool looks_up = pitch.penalty_area_half_width > std::fabs(ball.z) && up * ball.x > pitch.goal_area_x - 4.0f && std::fabs(turn(attack, r.w.on_pitch(r.w.at_ball).facing)) < 90.0f;

  std::optional<Vec3> found;
  float best = 0.0f, nearest = 10000.0f;
  for (const FreeRoom& room : r.s.rooms) {
    const std::optional<Vec3> place = place_in(room, man);
    if (!place) continue;
    const Vec3& to = *place;
    const float x = up * to.x;
    if (pitch.penalty_area_x - 2.0f > x || std::fabs(to.z) > pitch.goal_area_half_width + 2.5f || std::fabs(to.z - ball.z) < 5.0f || (pitch.penalty_area_x + 1.0f > x && up * p.x > x)) continue;
    const float squared = level_squared(p, to), from_ball = level_squared(ball, to);
    if (squared > 324.0f || from_ball < 64.0f) continue;
    const float way = direction(p, to), ball_way = direction(ball, to);
    if (std::fabs(turn(to_goal, way)) > 135.0f || std::fabs(turn(to_ball, way)) > 135.0f || (looks_up && std::fabs(turn(attack, ball_way)) > 100.0f)) continue;
    if (const float off = turn(attack, way); from_ball > 484.0f && std::fabs(off) > 55.0f && sign(turn(attack, to_ball)) != sign(off)) continue;
    const bool leaves = sent != kNone && level_squared(to, r.w.walker(r.mine(sent)).way_end) > 25.0f;
    const int mate = leaves ? sent : kNone, guards = leaves && guard != kNone ? guard % kShapeMen : kNone;
    const int32_t soon = r.w.frames(0.2f), second = r.w.frames(1.0f);
    const float far = std::sqrt(squared), pass = std::sqrt(from_ball);
    if (in_sector(other, to, 5.0f, 0.0f, 360.0f, soon, guards, kNone) || in_sector(r.t.side, to, 5.0f, 0.0f, 360.0f, second, man, mate)) continue;
    if (in_sector(other, p, far + 3.0f, way, 50.0f, soon, guards, kNone) || in_sector(r.t.side, p, far + 3.0f, way, 50.0f, soon, man, mate)) continue;
    if (from_ball > 576.0f && r.w.count_in_fan(other, ball, ball_way, 20.0f, pass, pass * 0.4f, false) != 0) continue;
    if (std::fabs(turn(attack, ball_way)) < 100.0f && in_sector(other, ball, pass + 3.0f, ball_way, 50.0f, soon, guards, kNone)) continue;
    bool closed = false;
    for (int n = 0; n < kShapeMen && !closed; ++n) {
      const int32_t q = other * kShapeMen + n;
      if (!r.w.on_pitch(q).takes_part || n == guards) continue;
      const Vec3& o = r.w.place(q);
      constexpr float kPassSpeed = 23.6111f;
      const float bearing = r.w.pitch->bearing[i(he)][i(q)];
      closed = cuts_way(ball, to, p, o, kPassSpeed, r.t.rate) >= 0.0f || (!ahead_of(to.x, o.x, 0.0f, up) && ahead_of(p.x, o.x, 1.0f, up) && level_squared(o, to) <= squared &&
                                                                          std::fabs(turn(attack, bearing)) <= 80.0f && std::fabs(turn(way, bearing)) <= 50.0f);
    }
    if (closed) continue;
    const float worth = worth_of(to);
    if (worth > best || (worth == best && nearest > squared)) found = to, best = worth, nearest = squared;
  }
  return found;
}

// 0x14061A160: how far that place is for him.
float CrossRuns::effort(int man, const Vec3& to) const {
  const Vec3& p = r.his(man);
  const float attack = r.w.up_way(), way = direction(p, to);
  float far = level(p, to);
  if (level_squared(p, to) > 2.0f && std::fabs(turn(attack, way)) > 85.0f) far += 10.0f;
  if (std::fabs(turn(wrapped_degrees(r.w.kept->goal(r.up).from[i(r.mine(man))] + 180.0f), way)) > 93.0f) far += 10.0f;
  if (r.past_ball(man, to) && std::fabs(turn(attack, way)) > 45.0f && std::fabs(to.z) > std::fabs(p.z)) far += 10.0f;
  return far;
}

// 0x14061C120
void CrossRuns::send_beside_goal() {
  const PitchMeasures& pitch = r.t.pitch;
  const float x = r.ball_up(), attack = r.w.up_way();
  const int32_t h = r.t.holder;
  if (pitch.penalty_area_x - 2.0f > x || between(pitch.penalty_area_half_width, pitch.goal.half_width, ramp_up(x, pitch.penalty_area_x, pitch.goal.line) * 100.0f) > std::fabs(r.t.ball.z)) return;
  if (pitch.penalty_area_x + 3.0f > r.up * r.w.their_line() || !RunRules::is_player(h) || h / kShapeMen != r.t.side) return;
  if ((std::fabs(turn(attack, r.w.moves_to(h))) < 65.0f && speed_of(r.w.expected(h)) > r.w.metres_at(22.5f)) || r.t.real_ball.y > 0.8f) return;
  for (int n = 0; n < kShapeMen; ++n)
    if (r.on_pitch(n) && orders[i(n)].task == Run::to_cross && orders[i(n)].next_648 == CrossPost::beside_goal) return;

  const int32_t sent = r.s.at_goal.player;
  std::array<float, 22> by = r.w.kept->goal(r.up).squared;
  if (RunRules::is_player(sent))
    for (int n = 0; n < kShapeMen; ++n) by[i(r.mine(n))] = level_squared(r.his(n), r.s.at_goal.place);
  int best = kNone;
  Vec3 place;
  float least = 0.0f;
  for (const int n : r.ordered(by)) {
    if (n == kNone || r.mine(n) == sent || r.mine(n) == h || r.s.shape->roles[i(n)] == Role::none) continue;
    const int32_t he = r.mine(n), task = orders[i(n)].task, rank = rank_now(n);
    const Vec3& p = r.his(n);
    if (rank < 2 || (rank == 2 && !(task >= Run::second_line && task <= Run::counter)) || r.s.kinds[i(n)] != 48) continue;
    if (r.through_for(n, true) || r.cross_for(n) || he == r.s.shape->staying_back[0] || he == r.s.shape->staying_back[1] || r.t.told(8, he) || r.lies(n) || !r.may_leave(n)) continue;
    if (pitch.penalty_area_x - 15.0f > r.up * p.x || std::fabs(p.z) > pitch.penalty_area_half_width || r.beyond(n, 2.0f)) continue;
    if (is_run(task, 0) && std::fabs(turn(attack, direction(p, r.w.walker(he).way_end))) < 60.0f && !r.guarded(he, attack, 90.0f, 20.0f, false) && !r.guarded(he, attack, 160.0f, 2.4f, false)) continue;
    if (pitch.goal.half_width > std::fabs(p.z) && r.up * p.x > pitch.penalty_mark_x - 5.0f && !r.opponents_near(he, 4.0f)) continue;
    if (!needs_ground_ball(n)) continue;
    const std::optional<Vec3> to = place_beside_goal(n);
    if (!to) continue;
    const float takes = effort(n, *to);
    if (best == kNone || takes < least) best = n, place = *to, least = takes;
  }
  if (best == kNone) return;
  send(best, CrossPost::beside_goal);
  orders[i(best)].place = place;
}

}  // namespace pes::match
