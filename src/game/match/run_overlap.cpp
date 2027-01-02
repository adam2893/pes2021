// Who goes past the man with the ball on the outside, and when he gives it up. Source: PES2021.exe 1.01.00, the addresses are in run_overlap.h; the names are probable.
#include "match/run_overlap.h"

#include <cmath>
#include <cstring>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/shape_helpers.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kOpenPlay = 1, kPutDown = 40;   // ShapeSight::part; the kind of action of a man who is about to take a free kick (probable)
constexpr int32_t kSentKind = 48;                 // WalkMan::kind (open)
float whole(const Vec3& step) { return std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z); }
bool same_side(const Vec3& a, const Vec3& b) { return sign(a.z) == sign(b.z); }
int32_t how(const ManOrders& his) {
  int32_t v;
  std::memcpy(&v, his.manner.data(), sizeof v);
  return v;
}
}  // namespace

int32_t OverlapRuns::third_of(const Vec3& place) const {
  if (r.t.pitch.half_width / 3.0f + 2.0f > std::fabs(place.z)) return 0;
  return sign(place.z) == r.up ? 2 : 1;
}

bool OverlapRuns::line_allows(int man) const {
  const float ball = r.up * r.his(leader).x, line = r.up * r.w.their_line();
  const bool sent = r.s.sent_forward == r.mine(man);
  switch (r.t.attack_level) {
    case 0: return false;
    case 1: return r.t.pitch.penalty_area_x - 10.0f <= ball;
    case 2: return ball >= 0.0f && (line - 15.0f <= ball || (sent && ball >= 15.0f));
    case 3: return line - 15.0f <= ball || ((r.w.holder_wishes[1] >= 2 || sent) && ball >= 15.0f);
    default: return true;
  }
}

// He is on the way of a mate who is already wide on this side.
bool OverlapRuns::mate_is_wide(int man, int other, float ahead, float across_, float edge, bool level_counts) const {
  const Vec3 &p = r.his(man), &q = r.his(other);
  const float mine = r.up * p.x, his = r.up * q.x;
  if (r.s.sent_forward == r.mine(man)) return his >= mine + ahead && std::fabs(p.z - q.z) < across_;
  return (level_counts ? his >= mine : his > mine) && std::fabs(q.z) > r.t.pitch.half_width - edge && same_side(p, q);
}

bool OverlapRuns::may_overlap(int man) const {
  const ShapeSight& t = r.t;
  const PitchMeasures& pitch = t.pitch;
  const int32_t he = r.mine(man);
  const float up = r.up;
  if (leader == man || r.t.nearest_to_ball == he || t.told(8, he) || r.lies(man) || !r.on_pitch(man)) return false;
  const Role role = r.role(man);
  if (role != Role::full_back && role != Role::side_midfielder && role != Role::winger) return false;
  if (t.instructions[0] == 1 && r.s.full_backs_wait && r.s.their_ball_zone == 0) return false;
  if (!line_allows(man)) return false;
  const Vec3 &p = r.his(man), &ball = r.his(leader);
  if ((!r.s.men[i(man)].always_overlaps && up * p.x > up * ball.x) || r.before.overlapping != he) return false;
  const bool sent = r.s.sent_forward == he;
  if (std::fabs(p.z - ball.z) - 5.0f > (sent ? 15.0f : 23.0f) || pitch.goal_area_half_width > std::fabs(p.z)) return false;
  // 0x1405A2F40
  Vec3 to{r.line, 0.0f, p.z};
  go(to, r.w.up_way(), 5.0f);
  if (std::fabs(to.x) > pitch.goal.line - 3.0f) to.x = std::copysign(pitch.goal.line - 3.0f, to.x);
  if (r.is_taken(man, to, false, true)) return false;
  float passes_at = p.z;                     // where he would go past
  if (std::fabs(ball.z) > std::fabs(p.z)) {
    if (std::fabs(p.x - ball.x) < 4.0f) return false;
    passes_at = (ball.z + p.z) * 0.5f;
  }
  const ShapeMan& his = t.men[i(man)];
  if (his.has_style(17) ? r.s.chance_to_attack != 2 : r.s.chance_to_attack == 0) return false;
  if (r.s.men[i(man)].always_overlaps) return true;
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || !r.on_pitch(n)) continue;
    const Vec3& q = r.his(n);
    if (sign(passes_at) != sign(q.z) || (q.x - p.x) * up < -4.0f) continue;
    const float edge = his.has_style(18) ? 0.0f : n == leader ? 5.0f : 8.0f;
    if (mate_is_wide(man, n, 0.0f, 10.0f, edge, true)) return false;
  }
  if (t.told(3)) return true;
  int outside = 0;
  for (int n = 0; n < kShapeMen; ++n) {      // also whoever is not on the pitch, a fault of the original
    const Vec3& q = r.w.place((1 - t.side) * kShapeMen + n);
    outside += up * q.x > up * p.x && same_side(p, q) && std::fabs(q.z) > std::fabs(p.z);
  }
  return outside < 2;
}

bool OverlapRuns::has_way_past(int man) const {
  const Vec3 &p = r.his(man), &ball = r.his(leader);
  if (std::fabs(ball.z) <= std::fabs(p.z) || std::fabs(ball.z) <= r.t.pitch.penalty_area_half_width) return true;
  return std::fabs(turn(r.w.on_pitch(r.mine(leader)).facing, direction(ball, Vec3{ball.x, 0.0f, 0.0f}))) <= 135.0f;
}

// The last touch was a pass to him that he may still be waiting for.
bool OverlapRuns::has_kicked_for(int man) const {
  const int32_t kind = r.w.touch_kind;
  return ((kind >= 1 && kind <= 3) || kind == 16) && r.m.kick_for == r.mine(man);
}

bool OverlapRuns::is_past_corner(int man) const {
  const PitchMeasures& pitch = r.t.pitch;
  const Vec3 &p = r.his(man), &ball = r.t.ball;
  return pitch.penalty_area_x - 4.0f <= r.up * p.x && pitch.penalty_area_half_width + 2.0f <= std::fabs(p.z) && pitch.goal_area_x - 5.0f <= r.up * ball.x &&
         pitch.penalty_area_half_width <= std::fabs(ball.z) && ahead_of(p.x, ball.x, 2.0f, r.up);
}

// Somebody else runs, while he himself is on his way to the outside: the original asks for his own way here, and not for that of the other one.
bool OverlapRuns::mate_runs_wide(int man) const {
  const Vec3& end = r.w.walker(r.mine(man)).way_end;
  if (!same_side(end, r.his(man)) || std::fabs(end.z) <= r.t.pitch.penalty_area_half_width) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && r.on_pitch(n) && is_run(r.task(n), 0)) return true;
  return false;
}

bool OverlapRuns::must_stop(int man) const {
  const ShapeSight& t = r.t;
  const PitchMeasures& pitch = t.pitch;
  const int32_t he = r.mine(man), by = r.w.at_ball;
  const float up = r.up;
  if ((t.part != kOpenPlay && t.restart_detail != 2) || !r.m.has_ball) return true;
  if (t.told(8, he)) return false;
  if (r.w.walker(he).work == 5 || r.lies(man)) return true;
  if (r.through_for(man, true)) return false;
  if (has_kicked_for(man)) return !(r.w.touch_kind == 2 && std::abs(r.m.frame - r.m.touch_frame) < static_cast<int32_t>(t.rate) / 3);
  const Vec3& p = r.his(man);
  if (r.beyond(man, 0.0f) && r.w.walker(he).pace <= 2 && whole(r.w.expected(he)) < r.w.metres_at(32.7f)) return true;
  if (is_past_corner(man)) return true;
  if (up * p.x > r.w.their_line() * up + 2.0f || pitch.goal_area_x < up * p.x) return true;
  if (!RunRules::is_player(by)) return false;

  const Vec3& ball = r.w.place(by);
  const ManOrders& his = (*r.s.before)[i(man)];
  const bool overlaps = his.task == Run::overlap;
  const bool free = (overlaps && his.manner[4] != 0 && r.w.men[i(man)].kind != kSentKind) || t.told(5) || r.w.holder_wishes[1] >= 2;
  if (overlaps && how(his) != 0) {
    if (static_cast<float>(r.way_lasts(man)) > t.rate * 2.0f && !same_side(p, ball) && std::fabs(ball.z) > pitch.half_width / 3.0f) return true;
  } else {
    if (up * p.x - up * ball.x > 20.0f) return true;
    if (!free && r.before.overlapping != he) {
      if (!t.told(4)) return true;
      if (!same_side(p, ball) && std::fabs(turn(r.w.on_pitch(by).facing, r.w.pitch->bearing[i(by)][i(he)])) > 100.0f) return true;
    }
    const Vec3 step = r.w.expected(by);
    const float squared = step.z * step.z + step.x * step.x, fast = square(r.w.metres_at(17.7f));
    if (std::fabs(turn(r.w.up_way(), r.w.moves_to(by))) < 22.5f && squared > fast && up * ball.x > pitch.penalty_area_x && up * p.x > pitch.penalty_area_x) return true;
    if (std::fabs(p.z) > pitch.half_width && up * ball.x > up * p.x && squared > fast) return true;
  }
  if (!free && overlaps && mate_runs_wide(man) && r.others_run_there(man)) return true;
  const ShapeMan& he_is = t.men[i(man)];
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || !r.on_pitch(n)) continue;
    const float edge = he_is.has_style(16) ? 1.0f : he_is.has_style(18) ? 0.0f : r.mine(n) == by ? 3.0f : 5.0f;
    if (mate_is_wide(man, n, 0.0f, 8.0f, edge, false)) return true;
  }
  return false;
}

void OverlapRuns::choose() {
  const ShapeSight& t = r.t;
  const float up = r.up;
  if (leader == RunRules::kNone || (RunRules::is_player(t.receiver) && t.receiver / kShapeMen != t.side)) return;
  bool free_kick = false;
  if (t.part != kOpenPlay) {
    if (t.restart_detail != 2 || !RunRules::is_player(r.w.at_ball) || r.w.walker(r.w.at_ball).action != kPutDown) return;
    free_kick = true;
  }
  int have = 0;
  bool given = false;
  for (int n = 0; n < kShapeMen; ++n) have += r.task(n) == Run::overlap, given |= orders[i(n)].task == Run::overlap;
  if (!r.m.has_ball || wanted <= have || (r.w.touch_kind == 3 && r.w.touch_detail == 3)) return;
  const Vec3& ball = r.his(leader);
  const int32_t with_ball = r.mine(leader);
  const PitchPlayer& has = r.w.on_pitch(with_ball);
  const float to_goal = r.w.kept->to_goal(with_ball, up);
  if (ahead_of(up * t.pitch.penalty_area_x, ball.x, 0.0f, up) || (wanted <= 1 && given)) return;
  if (!free_kick && r.w.walker(with_ball).pace == 4 && angle(to_goal, has.facing) < 30.0f) return;

  for (int n = 0; n < kShapeMen; ++n) {
    const ManOrders& his = orders[i(n)];
    WalkMan flags;
    flags.hurries = his.manner[4] != 0, flags.at_once = his.manner[16] != 0;
    const int32_t he = r.mine(n);
    const Vec3& p = r.his(n);
    if (!outranks(Run::overlap, his.task, flags) || (his.task == 16 && r.w.touch_kind == 3 && r.w.touch_detail == 5)) continue;
    if (r.w.men[i(n)].kind != kSentKind && his.task == Task::offers_himself) continue;
    if (r.s.idea_side != 3 && r.s.idea_side != 0 && third_of(p) == r.s.idea_side) continue;
    if (!may_overlap(n) || r.before.overlapping != he) continue;
    const float limit = t.men[i(n)].has_style(16) ? 180.0f : free_kick ? 130.0f : 120.0f;
    if (RunRules::is_player(t.holder) && std::fabs(p.z) > std::fabs(ball.z) && std::fabs(turn(has.facing, r.w.pitch->bearing[i(with_ball)][i(he)])) > limit) continue;
    if (!has_way_past(n)) continue;
    if (level_squared(ball, p) < 100.0f && angle(r.w.on_pitch(he).facing, r.w.up_way()) > 130.0f) continue;
    if (must_stop(n)) continue;
    int32_t post = 0;
    if (std::fabs(ball.z) > t.pitch.half_width - 6.0f && std::fabs(ball.z) > std::fabs(p.z))
      for (int q = 0; q < kShapeMen; ++q) {
        const int32_t other = (1 - t.side) * kShapeMen + q;
        if (std::fabs(turn(to_goal, r.w.pitch->bearing[i(with_ball)][i(other)])) < 20.0f && level(ball, r.w.place(other)) < 4.0f) {
          post = 16;                         // open: somebody stands between the man with the ball and the goal
          break;
        }
      }
    orders[i(n)].give(Run::overlap, r.m.frame);
    orders[i(n)].next_648 = post;
    return;
  }
}

bool OverlapRuns::ends(int man) const {
  const int32_t he = r.mine(man);
  const Walker& walks = r.w.walker(he);
  const bool there = third_of(r.his(man)) == r.s.idea_side_now || third_of(walks.way_end) == r.s.idea_side_now;
  if (there && r.s.kinds[i(man)] == kSentKind && !r.s.overlaps_end &&
      (!r.runs(man) || !r.beyond(man, -4.0f) || whole(r.w.expected(he)) < r.w.metres_at(22.5f) * 0.8f))
    return true;
  return must_stop(man);
}

}  // namespace pes::match
