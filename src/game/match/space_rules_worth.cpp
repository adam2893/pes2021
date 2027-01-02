// Which man of the team is free to run into a room, and what a place behind the others is worth for him.
#include <algorithm>

#include "math/ramp.h"
#include "match/holder_sight.h"
#include "match/space_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up;

namespace {
constexpr int32_t kTableDribble = 72, kBehindPass = 34, kHoldsPlace = 48;      // kinds of an action, of a task and of work (open)
}

bool SpaceRules::is_free_to_run(int man, int32_t run) const {
  const int32_t me = mine(man), work = w.walker(me).work;
  const bool counter = run == Run::counter;
  if (ball_man() == me || steps_out(me) || t.told(8, me)) return false;
  if (runs(man) && (task(man) != Run::pulls_away || way_lasts(man) < 2 * static_cast<int32_t>(t.rate))) return false;
  if (role(man) == Role::none || lies(man) || a.busy[i(man)] || beyond_now(man, -0.1f) || w.men[i(man)].kind != kHoldsPlace) return false;
  const Vec3& p = his(man);
  if (t.told(6) && !counter && zone(p) != 0 && !beyond(man, -12.0f) && rank(w.kept->goal(up).along, man) > 2 && up * line - 8.0f > ball_up()) return false;
  // Near the goal line the original asks for an opponent close to him, but it compares x with the width of the goal area: that never happens.
  if (!may_change(man, counter)) return false;
  if (((ball_up() > pitch.penalty_area_x && std::fabs(ball.z) > pitch.penalty_area_half_width) || !ahead(ball, p, 3.0f)) && work == Run::to_cross) return false;
  if ((!counter && short_pass_to(man)) || (w.walker(me).action == kTableDribble && task(man) == kBehindPass) || along(man) > pitch.goal_area_x) return false;
  return may_leave(man);
}
bool SpaceRules::may_change(int man, bool counter) const {
  const int32_t does = task(man), me = mine(man);
  if (does <= 1 || does == Run::pulls_away) return true;
  const Vec3& p = his(man);
  const auto &own = t.lines[i(t.side)], &theirs = t.lines[i(1 - t.side)];
  if ((ahead(own.middle, p.x, 0.0f) || zone(p) == 0) && has_room()) return true;
  if (ball_up() > up * own.front || (does == kBehindPass && ahead(theirs.back, p.x, -8.0f))) return true;
  if (is_player(w.pitch->near[i(me)][i(1 - t.side)][0].player) && level_squared(ball, p) < 4.0f) return true;
  if (counter && t.instructions[0] == 0) return true;
  const int32_t least = up * own.middle > ball_up() && does == kBehindPass ? 2 * static_cast<int32_t>(t.rate) : w.frames(0.5f);
  return way_lasts(man) > least;
}

float SpaceRules::worth(int man, const Vec3& place) const {
  const auto inside = [&](const Vec3& at) { return std::fabs(at.x) <= pitch.goal.line && std::fabs(at.z) <= pitch.half_width; };
  const Vec3& p = his(man);
  const float deep = ramp_up(ball_up(), 13.0f, pitch.penalty_area_x - 10.0f) * 20.0f + 30.0f, least = 100.0f - deep;
  const float post = pitch.goal.half_width, edge = pitch.penalty_area_half_width;
  float best = 0.0f;
  const auto look_at = [&](const Vec3& at) {
    const float wide = std::fabs(at.z);
    float points = ((ramp_down(wide, post, edge) * deep + least) + 0.0f) * ramp_down(level(ball, at), 20.0f, 60.0f);
    if (post + 2.0f > wide && at.x * up > pitch.penalty_area_x) points += 20.0f;
    if (wide > post && edge > wide && at.x * up > pitch.penalty_area_x + 4.0f) points += 20.0f;
    if (!guarded(mine(man), direction(p, at), 60.0f, 50.0f, false)) points += 20.0f;
    best = std::max(head_start(man, at) * std::clamp(points, 0.0f, 100.0f), best);
  };
  Vec3 at{line + up * 4.0f, 0.0f, place.z};
  for (int k = 0; k < 3 && inside(at); ++k, at.x += up * 4.0f) {
    look_at(at);
    for (const float aside : {3.5f, -3.5f})
      if (const Vec3 beside{at.x, at.y, at.z + aside}; inside(beside)) look_at(beside);
  }
  return best;
}
float SpaceRules::head_start(int man, const Vec3& place) const {
  const int32_t me = mine(man), marker = follower(man);
  int32_t nearest = kNone;                   // of those who look after nobody else
  float squared = 100000.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n), whom = w.followed[i(n)];
    if (!w.on_pitch(q).takes_part || (is_player(whom) && whom != me) || squared <= level_squared(w.place(q), place)) continue;
    squared = level_squared(w.place(q), place), nearest = q;
  }
  const auto is_followed = [&](int32_t q) {
    for (int n = 0; n < kShapeMen; ++n)
      if (on_pitch(n) && t.men[i(n)].follows == q) return true;
    return false;
  };
  const Vec3 from = soon(man, 0.4f);
  const int32_t takes = runs_there(me, place);
  float start = 1.0f;
  const auto against = [&](int32_t q) {
    const Vec3 comes = plus(w.place(q), static_cast<float>(w.frames(0.4f)), w.on_pitch(q).velocity);
    if (up * from.x > up * comes.x) return;
    int32_t later = runs_there(q, place) - takes + w.frames(0.2f);
    if (beside_toucher(man) && std::fabs(from.x - comes.x) < 1.2f && std::fabs(from.z - comes.z) < 3.5f) later += w.frames(0.3f);
    start = std::min(ramp_up(static_cast<float>(later), 0.0f, static_cast<float>(w.frames(0.4f))), start);
  };
  if (is_player(marker)) against(marker);
  if (is_player(nearest) && nearest != marker && !is_followed(nearest)) against(nearest);
  return start;
}

// That the place where he runs already is a good one (more than 50) was to be enough; see edge_is_enough() for why it never is.
bool SpaceRules::nobody_better(const SpaceTry& v, const SpaceFlags&) const {
  if (ball_up() > pitch.penalty_area_x - 12.0f || own_at_ball() == mine(v.man)) return true;
  constexpr int32_t kAnyRun = 126;
  for (const int n : ordered(w.kept->goal(up).along)) {
    if (n == kNone || n == v.man || !is_free_to_run(n, kAnyRun)) continue;
    const Vec3& p = his(n);
    if (!ahead(line, p.x, -18.0f)) return true;
    if (apart(p, v.to) > 7.0f) continue;
    bool covered = false;                    // the original looks only at those who are not on the pitch: a fault of it
    for (int k = 0; k < kShapeMen && !covered; ++k) {
      const int32_t q = other(k), whom = w.followed[i(k)];
      covered = !w.on_pitch(q).takes_part && q != w.their_keeper && (!is_player(whom) || whom == mine(n)) && in_fan(w.place(q), p, up_way, 70.0f, 50.0f, 0.0f);
    }
    if (!covered && worth(n, {line, 0.0f, p.z}) >= 50.0f) return false;
  }
  return true;
}

}  // namespace pes::match
