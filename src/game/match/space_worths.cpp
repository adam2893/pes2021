#include "match/space_worths.h"

#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/team_tasks.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up;

// The last row of the others, as far as it stands before him: who, and z.
std::vector<Keyed> SpaceWorths::last_row_before(int man) const {
  std::vector<Keyed> out;
  for (int n = 0; n < kShapeMen; ++n)
    if (const int32_t q = other(n); w.on_pitch(q).takes_part && q != w.their_keeper && along(man) <= up * w.place(q).x && a.no_seat[i(n)]) out.push_back({q, w.place(q).z});
  sort_by_key(out);
  return out;
}

// What the lane loses because another one is there or goes there.
float SpaceWorths::taken_off(int man, int mate, const Vec3& lane, float way_left) const {
  const Vec3 &p = his(man), &q = his(mate);
  const float deep = std::fabs(line - q.x);
  if (runs(mate)) {
    const Vec3 end = run_end(mate);
    float often = ramp_down(std::fabs(lane.z - end.z), 5.0f, 11.0f);
    if (now[i(mate)].task == Run::overlap) {
      often = ramp_down(deep, 8.0f, 18.0f) * often;
      if (pitch.penalty_area_half_width > std::fabs(lane.z)) often = often * 0.0f;
    } else if (along(man) > along(mate)) {
      often = (ramp_up(std::fabs(p.x - q.x), 8.0f, 15.0f) * ramp_down(deep, 12.0f, 24.0f)) * often;
    }
    return (sign(lane.z - ball.z) != sign(end.z - ball.z) ? 50.0f : 70.0f) * often;
  }
  if (runs(man) || w.walker(mine(mate)).pace < 3) return 0.0f;
  const Vec3 end = way_end(mine(mate));
  if (off_up(direction(q, end)) >= 24.0f) return 0.0f;
  return ((ramp_down(std::fabs(lane.z - end.z), 4.0f, 8.0f) * 50.0f) * ramp_down(std::fabs(line - end.x), 4.0f, 9.0f)) * ramp_down(way_left, 5.0f, 9.0f);
}

bool SpaceWorths::gets_in_ball_mans_way(int man, const Vec3& lane, const Vec3& ball_man) const {
  const Vec3& p = his(man);
  const float far = square(p.z - lane.z) + square(p.x - line);
  if (square(ball_man.z - lane.z) + square(ball_man.x - line) <= far) return true;
  return far >= 7.8399997f && std::fabs(p.z - ball_man.z) >= 3.0f && off_up(direction(p, lane)) >= 20.0f && off_up(direction(p, ball_man)) >= 22.0f;
}

void SpaceWorths::judge_lanes(LaneWorths& worths) const {
  constexpr int32_t kLetGo = 17;             // an idea of the team
  if (m.last_restart != 1) return;
  const int32_t by = own_at_ball();
  Vec3 ball_man = ball;
  if (is_player(by) && by == t.holder) ball_man = plus(w.place(by), static_cast<float>(w.frames(0.5f)), w.on_pitch(by).velocity);
  for (int man = 0; man < kShapeMen; ++man) {
    const int32_t me = mine(man);
    if (!on_pitch(man) || me == w.keeper || (me & 3) != (m.frame & 3)) continue;
    const Vec3& p = his(man);
    const std::vector<Keyed> row = last_row_before(man);
    for (int k = 0; k < kStrips; ++k) {
      const Vec3 lane{line, 0.0f, (pitch.half_width - 2.0f) - static_cast<float>(k + k)};
      if (std::fabs(p.z - lane.z) > 25.0f) continue;
      const float far = square(p.z - lane.z) + square(p.x - line);
      float worth = 50.0f;
      for (int n = 0; n < kShapeMen; ++n) {
        if (!on_pitch(n) || n == man || mine(n) == by || (now[i(n)].task == 1 && a.let_go[i(n)] && w.idea == kLetGo)) continue;
        const Vec3& q = his(n);
        const float deep = q.x - line, aside = q.z - lane.z;
        if (far > square(aside) + square(deep) && std::fabs(deep) < 10.0f && std::fabs(aside) < 8.0f) worth = worth - (ramp_down(std::fabs(lane.z - q.z), 4.0f, 8.0f) * 50.0f) * ramp_down(std::fabs(line - q.x), 4.0f, 10.0f);
        worth = worth - taken_off(man, n, lane, level(q, way_end(mine(n))));
      }
      if (gets_in_ball_mans_way(man, lane, ball_man)) worth = worth - (ramp_down(std::fabs(lane.z - ball_man.z), 3.0f, 6.0f) * 50.0f) * ramp_down(std::fabs(line - ball_man.x), 3.0f, 6.5f);
      for (size_t n = 0; n + 1 < row.size() && n < 10; ++n) {               // in the middle between two of the last row
        const float from = row[n].key, to = row[n + 1].key;
        if (from > lane.z || lane.z > to) continue;
        const auto looks_after_him = [&](int32_t q) { return w.pitch->near[i(q)][i(t.side)][0].player == me; };
        if (std::fabs((((to - from) * 50.0f) / 100.0f + from) - lane.z) < 4.0f) worth = worth + (looks_after_him(row[n].man) && looks_after_him(row[n + 1].man) ? 40.0f : 25.0f);
        break;
      }
      worths[i(man)][i(k)] = static_cast<int32_t>(worth);
    }
  }
}

std::array<float, kShapeMen> SpaceWorths::judge_runs() const {
  std::array<float, kShapeMen> out{};
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && runs(n)) out[i(n)] = worth(n, run_end(n));
  return out;
}

Crowd crowd_before_goal(const RunRules& r) {
  const WalkSight& w = r.w;
  const Vec3& ball = r.t.ball;
  const float wide = r.t.pitch.goal_area_half_width + 3.0f, back = r.t.lines[r.i(1 - r.t.side)].back;
  const auto ahead = [&](float x, float other, float metres) { return ahead_of(x, other, metres, r.up); };
  const auto counts = [&](const Vec3& p) { return std::fabs(ball.z - p.z) <= 34.0f || std::fabs(p.z) <= wide; };
  Crowd out;
  const int32_t by = r.own_at_ball();
  if (!r.is_player(by) || ahead(w.place(by).x, ball.x, 12.0f) || r.up * ball.x > r.t.pitch.penalty_area_x || ahead(back, ball.x, 12.0f)) return out;
  const auto& along = w.kept->goal(r.up).along;
  const RunRules::Men men = r.ordered(along);
  const std::array<int32_t, kShapeMen> others = r.ordered_others(along);
  bool behind = false;                       // only from the man at the ball on; the original never finds him if he is the first
  for (size_t k = 1; k < men.size() && men[k] != r.kNone; ++k) {
    const int last = men[k];
    behind = behind || r.mine(last) == by;
    const Vec3& p = r.his(last);
    if (!behind || !counts(p)) continue;
    if (!ahead(back, p.x, -12.0f) && !ahead(ball.x, p.x, -7.0f)) return out;
    int goes = 0, stay = 0;
    uint32_t who = 0;
    for (const int n : men) {
      if (n != last && !counts(r.his(n))) continue;
      ++goes, who |= 1U << n;
      if (n == last) break;
    }
    if (goes < 2) continue;
    float from = -1000.0f, to = 1000.0f;
    for (const int32_t q : others) {
      if (!r.is_player(q)) break;
      if (q == w.their_keeper) continue;
      const Vec3& at = w.place(q);
      if (!ahead(p.x, at.x, 0.0f)) break;
      if (counts(at)) ++stay, from = std::max(at.z, from), to = std::min(at.z, to);
    }
    if (stay <= 3 && goes >= stay) out.known = true, out.men = who, out.from = from, out.to = to;
  }
  return out;
}

}  // namespace pes::match
