// Who runs into the box while a cross may come, and for which post. Source: PES2021.exe 1.01.00, 0x14061CCC0, 0x14061A640 and what they call; the names are probable.
#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/holder_sight.h"
#include "match/run_to_cross.h"
#include "match/shape_helpers.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::turn;

namespace {
constexpr bool plain_pass(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
float speed_of(const Vec3& step) { return std::sqrt(step.z * step.z + step.x * step.x); }
}  // namespace

int32_t CrossRuns::rank_now(int man) const {
  const ManOrders& his = orders[i(man)];
  WalkMan flags;
  flags.hurries = his.manner[4] != 0, flags.at_once = his.manner[16] != 0;
  return rank_of(his.task, his.task, flags);
}
void CrossRuns::send(int man, int32_t post) {
  orders[i(man)].give(Run::to_cross, r.m.frame);
  orders[i(man)].next_648 = post;
}

// Who of the other team looks after him. 0x140A62850
int32_t CrossRuns::follower(int man) const {
  for (int n = 0; n < kShapeMen; ++n)
    if (const int32_t q = (1 - r.t.side) * kShapeMen + n; r.w.on_pitch(q).takes_part && r.w.followed[i(n)] == r.mine(man)) return q;
  return kNobodyInShape;
}

// 0x140619000 with 0x140618E40
int32_t CrossRuns::first_post(int man, const Four& four) const {
  if (r.runs_to_post(man, CrossPost::near) || r.runs_to_post(man, CrossPost::far)) return r.post(man);
  const Vec3& p = r.his(man);
  int32_t post = r.beside_ball(p) ? CrossPost::near : CrossPost::far;
  if (r.task(man) != Run::to_cross || r.post(man) == CrossPost::behind)
    if (const int32_t f = follower(man); std::fabs(p.z) <= 2.0f && RunRules::is_player(f)) {
      const Vec3& other = r.w.place(f);      // he goes round whoever follows him
      if (std::fabs(turn(r.w.up_way(), direction(p, other))) <= 90.0f) post = sign(other.z - p.z) == sign(r.t.ball.z - p.z) ? CrossPost::far : CrossPost::near;
    }
  const bool heads = r.heads_at_far_post(man);
  if (heads) post = CrossPost::far;
  if (post != CrossPost::far) return post;
  for (const int q : four) {
    if (q == kNone || q == man || !r.on_pitch(q)) continue;
    const Vec3& o = r.his(q);
    if (heads && level_squared(o, p) < 100.0f) continue;
    if (std::fabs(o.z) <= r.t.pitch.goal_area_half_width + 3.0f && std::fabs(o.x - p.x) <= 12.0f && std::fabs(p.z - r.t.ball.z) <= std::fabs(o.z - r.t.ball.z)) return CrossPost::near;
  }
  return post;
}

int32_t CrossRuns::which_post(int man, const Four& four) const {
  const PitchMeasures& pitch = r.t.pitch;
  const Vec3 &ball = r.t.ball, &p = r.his(man);
  const auto place_of = [&](int32_t post, float half) {
    const float z = sign(ball.z) * half;
    return Vec3{sign(ball.x) * pitch.goal_area_x, 0.0f, post == CrossPost::far ? z * -1.0f : z};
  };
  const auto squared = [](const Vec3& a, const Vec3& b) { return square(a.z - b.z) + square(a.x - b.x); };
  int32_t post = first_post(man, four);
  const Vec3 at = place_of(post, pitch.goal.half_width);      // and it stays this one in what follows
  const float already = r.runs_to_post(man, post) ? -5.0f : 0.0f;
  const float near = square(std::sqrt(squared(p, at)) + already);
  const bool in_box = r.ball_up() > pitch.penalty_area_x;

  // Another run already leads to this post: then to the other one, or not at all.
  const auto other_runs = [&](const Vec3& to, float limit, auto&& besides) {
    for (int n = 0; n < kShapeMen; ++n)
      if (n != man && r.on_pitch(n) && r.runs(n) && std::fabs(r.run_end(n).z - to.z) <= 4.5f && squared(r.his(n), to) <= limit && besides(r.his(n))) return true;
    return false;
  };
  const bool taken = other_runs(at, near, [&](const Vec3& o) {
    const float his = std::fabs(o.z - ball.z), mine = std::fabs(p.z - ball.z);
    return (post == CrossPost::near ? his <= mine : mine <= his) || std::fabs(o.z - p.z) <= 2.5f;
  });
  if (taken) {
    post = post == CrossPost::near ? CrossPost::far : CrossPost::near;
    const Vec3 to = place_of(post, pitch.goal.half_width);
    if (other_runs(to, squared(p, to), [](const Vec3&) { return true; })) return CrossPost::behind;
  }

  // Of those who would go there, the nearest; some count as nearer. `other`: the second time, for the other post.
  const auto sorted = [&](int32_t for_post, const Vec3& to, bool other) {
    std::vector<Keyed> men;
    const float side = other ? sign(ball.x) : sign(ball.z);   // x instead of z: a fault of the original
    for (const int q : four) {
      if (q == kNone || first_post(q, four) != for_post) continue;
      const Vec3& o = r.his(q);
      float far = std::sqrt(squared(o, to));
      if (r.runs_to_post(q, for_post) && (other || r.s.men[i(q)].stage >= 9)) far += other ? -5.0f : -7.5f;
      const Role role = r.s.shape->roles[i(q)];
      if (!in_box && (role == Role::second_striker || role == Role::centre_forward)) far += -7.0f;
      if (for_post == CrossPost::far) {
        const bool heads = r.heads_at_far_post(q);
        if (heads) far += other ? -7.0f : -15.0f;
        for (const int n : r.ordered(r.s.from_touch_line[ball.z > 0.0f ? 1 : 0])) {      // from the far side of the pitch: somebody before him makes him later
          if (n == q) break;
          if (n == kNone) continue;
          const Vec3& v = r.his(n);
          if (heads && level_squared(v, o) < 100.0f) continue;
          if (std::fabs(v.z) > pitch.goal_area_half_width + 3.0f || std::fabs(v.z - o.z) > 12.0f) continue;
          if (other ? std::fabs(o.z) > std::fabs(v.z) && sign(o.z) != sign(ball.z) : std::fabs(o.z - ball.z) > std::fabs(v.z - ball.z)) continue;
          far += 10.0f;
          break;
        }
        if (side != sign(o.z) && std::fabs(o.z) > 5.0f) far += other ? -5.0f : -4.0f;
      } else if (side == sign(o.z) || std::fabs(o.z) < 3.5f) {
        far += other ? -5.0f : -4.0f;
      }
      men.push_back({q, far});
    }
    sort_by_key(men);
    return men;
  };
  const std::vector<Keyed> men = sorted(post, at, false);
  const auto narrow = [&](const Vec3& v) { return std::fabs(v.z) < 13.0f || sign(v.z) != sign(ball.z); };
  if (!men.empty() && men[0].man == man) {
    if (men.size() < 2 || std::fabs(men[1].key - men[0].key) > 5.0f) return post;
    const Vec3& o = r.his(men[1].man);
    if (std::fabs(at.z - o.z) > std::fabs(at.z - p.z)) return post;
    if (post == CrossPost::near && narrow(p) && std::fabs(o.z - ball.z) > std::fabs(p.z - ball.z)) return CrossPost::near;
  } else if (men.size() >= 2 && men[1].man == man) {
    const Vec3& o = r.his(men[0].man);
    const float later = std::fabs(men[1].key - men[0].key);
    const bool outside = later <= 10.0f && post == CrossPost::near && narrow(o) && std::fabs(p.z - ball.z) > std::fabs(o.z - ball.z);
    if (!outside && !(later > 5.0f) && !(std::fabs(at.z - o.z) < std::fabs(at.z - p.z))) return post;
  }
  // So the other post, if he is the nearest to that one.
  if (std::fabs(p.z) > pitch.goal_area_half_width + 3.0f) return CrossPost::behind;
  const int32_t second = post == CrossPost::near ? CrossPost::far : CrossPost::near;
  const std::vector<Keyed> others = sorted(second, place_of(second, pitch.goal_area_half_width), true);
  return !others.empty() && others[0].man == man ? second : CrossPost::behind;
}

// 0x14061B830
bool CrossRuns::stands_so(int man, const Four& chosen) const {
  const Vec3 &p = r.his(man), &ball = r.t.ball;
  const auto before_him = [&](const Vec3& o) {
    const bool near_side = r.beside_ball(p), his_near = r.beside_ball(o);
    const float mine = std::fabs(p.z - ball.z), his = std::fabs(o.z - ball.z);
    return (near_side && his_near && his > mine) || (!near_side && !his_near && mine > his);
  };
  for (const int q : chosen) {
    if (q == kNone) continue;
    const Vec3& o = r.his(q);
    if (before_him(o) || (std::fabs(p.z - o.z) < 7.5f && sign(p.z) == o.z * o.z)) return true;      // the square instead of the sign: a fault of the original
  }
  for (const int q : r.ordered(r.w.kept->goal(r.up).along)) {
    if (q == man) return false;
    if (q == kNone || r.task(q) != Run::to_cross) continue;
    const Vec3& o = r.his(q);
    if (before_him(o) || (std::fabs(p.z - o.z) < 7.5f && sign(p.z) == sign(o.z))) return true;
  }
  return false;
}

// 0x140617A10
int CrossRuns::mate_in_fan() const {
  const int32_t by = r.w.at_ball;
  if (!RunRules::is_player(by)) return kNone;
  const Vec3& from = r.w.place(by);
  for (const Neighbour& who : r.w.pitch->near[i(by)][i(r.t.side)]) {
    if (!RunRules::is_player(who.player) || who.player == by) continue;
    const int man = who.player % kShapeMen;
    if (r.s.shape->roles[i(man)] == Role::centre_forward || who.distance_squared > 625.0f) continue;
    if (in_fan(r.his(man), r.t.ball, r.w.home_way(), 80.0f, 25.0f, 0.0f)) return man;
    if (std::fabs(from.z) > r.t.pitch.penalty_area_half_width && in_fan(r.his(man), from, r.w.home_way(), 80.0f, 25.0f, 0.0f)) return man;
  }
  return kNone;
}

// Somebody waits at the edge of the box. 0x14061BC50
void CrossRuns::send_to_edge() {
  const PitchMeasures& pitch = r.t.pitch;
  const float wide = std::fabs(r.t.ball.z), x = r.ball_up();
  if (wide > pitch.penalty_area_half_width + 3.0f || pitch.goal_area_half_width > wide || x > pitch.penalty_area_x || pitch.penalty_area_x - 18.0f > x || r.w.holder_wishes[2] <= 0) return;
  for (int n = 0; n < kShapeMen; ++n)
    if (r.on_pitch(n) && orders[i(n)].task == Run::to_cross && orders[i(n)].next_648 == CrossPost::edge) return;
  for (const int n : r.ordered(r.w.kept->goal(r.up).squared)) {
    if (n == kNone) return;
    const ManOrders& his = orders[i(n)];
    const ShapeMan& he = r.t.men[i(n)];
    const Vec3& p = r.his(n);
    if (r.s.shape->roles[i(n)] < Role::centre_midfielder || rank_of(his.task, Task::none, {}) <= 0) continue;
    if ((his.task == Task::base && his.manner[16] != 0) || his.task == Run::second_line || (his.task == Run::chance && r.s.worth[i(n)] > 50.0f)) continue;
    if (!(he.has_style(2) || he.has_style(3) || he.has_style(9)) || r.beyond(n, -0.4f)) continue;
    if (his.task == Run::chance) {
      const Vec3 end = r.run_end(n);
      if (std::fabs(end.z) < 7.0f && !r.beside_ball(end)) continue;
    }
    if (std::fabs(p.z) > pitch.goal_area_half_width || pitch.penalty_area_x - 10.0f > r.up * p.x) continue;
    send(n, CrossPost::edge);
    return;
  }
}
// And a tall one comes from behind, when only few are in the box. 0x14061CB00
void CrossRuns::send_tall_one() {
  const PitchMeasures& pitch = r.t.pitch;
  if (r.s.attack_level < 2 || r.w.holder_wishes[2] <= 0 || pitch.penalty_area_half_width > std::fabs(r.t.ball.z) || pitch.penalty_area_x - 7.0f > r.ball_up()) return;
  for (const int n : r.ordered(r.w.kept->goal(r.up).squared)) {
    if (n == kNone) return;
    if (r.s.shape->roles[i(n)] < Role::centre_midfielder || rank_of(Run::to_cross, Task::none, {}) > rank_now(n) || !r.heads_from_behind(n)) continue;
    send(n, CrossPost::behind);
    return;
  }
}

void CrossRuns::choose() {
  const ShapeSight& t = r.t;
  const PitchMeasures& pitch = t.pitch;
  const Vec3& ball = t.ball;
  const int32_t by = r.own_at_ball();
  if (!r.s.has_ball || t.part != 1 || !RunRules::is_player(by) || !past_halfway()) return;
  constexpr int32_t kThird = 3;              // open: a kind of touch, with its detail 5
  if (r.w.touch_detail == 5 && r.w.touch_kind == kThird && r.w.restart_frames < static_cast<int32_t>(r.w.frames(5.0f))) return;
  if (plain_pass(r.w.touch_kind) && std::abs(r.m.frame - r.m.touch_frame) < 2) return;
  send_beside_goal();
  send_to_edge();

  const auto wanted = static_cast<size_t>(r.wanted_in_box());
  const auto& along = r.w.kept->goal(r.up).along;
  Four four{kNone, kNone, kNone, kNone}, chosen{kNone, kNone, kNone, kNone};
  size_t joined = 0, count = 0;              // those with the task, and all who go into the box
  for (int n = 0; n < kShapeMen; ++n) {
    if (orders[i(n)].task == Run::to_cross && joined <= 3) {
      four[joined++] = n, ++count;
    } else if (r.rank(along, n) < 3 && std::fabs(r.his(n).z) < pitch.goal_area_half_width && r.runs(n)) {
      ++count;
    }
  }
  for (const int n : four)
    if (n != kNone && orders[i(n)].next_648 != CrossPost::beside_goal && orders[i(n)].next_648 != CrossPost::edge) orders[i(n)].next_648 = which_post(n, four);
  if (count >= wanted) {
    if (count <= 2) send_tall_one();
    return;
  }
  if (r.w.touch_kind == kThird && (r.m.touch_64 == 3 || r.m.touch_64 == 4)) return;

  // All of them, the nearest to the goal first; whoever heads well counts as nearer.
  const auto& squared = r.w.kept->goal(r.up).squared;
  std::vector<Keyed> men;
  for (const int n : r.ordered(squared)) {
    if (n == kNone) continue;
    const Vec3& p = r.his(n);
    float far = std::sqrt(squared[i(r.mine(n))]);
    if (r.is_target(n)) far += -6.0f;
    if (r.strong_in_air(n)) far += -6.0f;
    if (r.w.holder_wishes[2] > 0 && r.heads_from_behind(n)) far += -6.0f;
    if (r.role(n) < Role::second_striker && level_squared(p, ball) < 324.0f) far += 10.0f;
    if (r.beside_ball(p) && std::fabs(p.z) > pitch.goal_area_half_width + 2.0f && r.up * p.x > pitch.penalty_mark_x) far += 20.0f;
    men.push_back({n, far});
  }
  sort_by_key(men);

  const float x = r.ball_up(), wide = std::fabs(ball.z);
  const bool beside_box = x > pitch.penalty_mark_x && wide > pitch.goal_area_half_width - 1.5f && pitch.penalty_area_half_width > wide, can = r.can_cross_now(), all = t.told(7);
  const int mate = mate_in_fan();
  size_t looked_at = 0;
  const auto fits = [&](int n) {
    const int32_t he = r.mine(n);
    const Vec3& p = r.his(n);
    const Role role = r.s.shape->roles[i(n)];
    const bool sent = r.s.into_box[i(n)], from_front = role > Role::defensive_midfielder;
    if (!r.on_pitch(n) || he == by) return false;
    if (!sent && !(all && r.s.attack_level >= 3 && from_front) && !r.s.may_join[i(n)]) return false;
    if (r.lies(n) || he == r.s.shape->staying_back[0] || he == r.s.shape->staying_back[1] || t.told(8, he)) return false;
    const bool may = r.may_cross(n);
    if ((!may && !r.may_go_in(n, false)) || r.s.keeps_out[i(n)] || !r.may_leave(n) || r.beyond_now(n, 5.0f)) return false;
    if (!((can && looked_at <= 1) || beside_box || (mate != kNone && mate != n && std::fabs(p.z) <= pitch.penalty_area_half_width + 2.0f)) && std::fabs(p.z - ball.z) < 12.0f) return false;
    if (std::fabs(p.z) > wide && r.beside_ball(p)) return false;
    ++looked_at;
    if (!from_front && r.s.shape->sent_forward != he && pitch.penalty_area_x - 12.0f > x) return false;
    if (!all && !sent && !(looked_at <= wanted && from_front && may)) {
      const bool other_side = looked_at <= 5 && !r.beside_ball(p) && std::fabs(ball.z - p.z) >= 22.0f && from_front;
      if (!other_side && std::fabs(p.x - r.w.their_line()) > 15.0f && !ahead_of(r.up * pitch.penalty_area_x, p.x, -5.0f, r.up)) return false;
      if (ahead_of(ball.x, p.x, -5.0f, r.up) && !(pitch.penalty_area_x - 10.0f <= x && r.has_open_wing(false))) return false;
    }
    if (!sent && rank_of(Run::to_cross, Task::none, {}) > rank_now(n)) return false;
    if (orders[i(n)].task == Run::to_cross || r.comes_short(n) || r.midfield_goes(n)) return false;
    if (t.told(1) && !(pitch.penalty_area_x - 12.0f <= x && may)) {       // the wings stay wide
      const float place = r.before.places[i(n)].z, half = pitch.penalty_area_half_width;
      if (!r.beside_ball(p) && std::fabs(place) > half && std::fabs(ball.z - place) > 40.0f) return false;
      if (outermost_of_row(t, *r.s.shape, n, false) &&
          (role == Role::winger || role == Role::side_midfielder || (role == Role::second_striker && std::fabs(r.s.shape->formation[0][i(n)].z) > half && r.s.shape->rows[1][2].men > 2)))
        return false;
    }
    return true;
  };
  int waiting = kNone;                       // he goes only if nobody better comes after him
  const auto take = [&](int n) {
    chosen[count++] = n;
    if (joined < 4) four[joined++] = n;
  };
  for (size_t at = 0; at < men.size() && count < wanted; ++at) {
    const int n = men[at].man;
    if (!fits(n)) continue;
    const auto free = [&] { return count >= 2 || !stands_so(n, chosen); };
    if (waiting == kNone) {
      if (free()) take(n);
      else waiting = n;
    } else if (!ahead_of(r.his(waiting).x, r.his(n).x, -10.0f, r.up)) {
      take(std::exchange(waiting, kNone));
    } else if (free()) {
      take(n);
    } else if (at + 1 >= men.size()) {
      take(std::exchange(waiting, kNone));
    }
  }
  if (count < wanted && waiting != kNone) {
    chosen[count] = waiting;
    if (joined < 4) four[joined] = waiting;
  }
  for (size_t n = 0; n < wanted; ++n)
    if (chosen[n] != kNone) send(chosen[n], which_post(chosen[n], four));
}

// The ball is in the other half. 0x140A4CA60
bool CrossRuns::past_halfway() const { return r.up * r.t.real_ball.x > 0.0f; }

// 0x14061B110: he has run in too soon, and comes back from the goal line.
bool CrossRuns::runs_back(int man) const {
  const Vec3 &p = r.his(man), &end = r.w.walker(r.mine(man)).way_end;
  const float box = r.t.pitch.penalty_area_x, x = r.ball_up();
  const ManOrders& his = orders[i(man)];
  const ManOrders::Entry& last = his.written[i(his.newest)];
  if (box - 2.0f > r.up * p.x || static_cast<uint32_t>(last.until - last.since) < static_cast<uint32_t>(r.w.frames(1.0f)) || r.s.men[i(man)].stage >= 9) return false;
  if (std::fabs(turn(r.w.up_way(), direction(p, end))) < 95.0f || level_squared(p, end) < 1.44f || x > box - 3.0f || x > p.x * r.up || std::fabs(p.x - r.t.ball.x) < 6.0f) return false;
  return (!r.t.told(7) && !r.s.into_box[i(man)]) || !r.may_cross(man);
}
// 0x14061AD10: no cross may come any more.
bool CrossRuns::cross_is_off(int man) const {
  const Vec3 &p = r.his(man), &ball = r.t.ball;
  const PitchMeasures& pitch = r.t.pitch;
  const float attack = r.w.up_way(), x = r.ball_up(), wide = std::fabs(ball.z);
  if (r.may_cross(man) || std::fabs(p.z - ball.z) > 20.0f || level_squared(p, ball) > 1024.0f) return false;
  const float way = direction(p, r.w.walker(r.mine(man)).way_end);
  if (wide > pitch.goal_area_half_width - 2.0f && std::fabs(ball.z - p.z) > 3.0f && !ahead_of(ball.x, p.x, 1.2f, r.up) && x > pitch.penalty_mark_x && std::fabs(turn(attack, way)) < 70.0f) return false;
  if (r.beyond(man, -8.0f) && r.up * p.x <= pitch.penalty_mark_x && std::fabs(p.x - ball.x) <= 12.0f && !r.guarded(r.mine(man), attack, 90.0f, 20.0f, false) &&
      std::fabs(turn(attack, r.w.moves_to(r.mine(man)))) <= 65.0f && per_frame(17.0f, r.t.rate) <= speed_of(r.w.expected(r.mine(man))))
    return false;
  return orders[i(man)].next_648 != CrossPost::edge || pitch.penalty_area_half_width + 4.5f <= wide || wide <= pitch.goal_area_half_width - 1.5f || pitch.penalty_area_x + 1.5f <= x || x <= pitch.penalty_area_x - 19.5f;
}
// 0x1406431E0: nobody else of the team, who does not run yet, could be there sooner.
bool CrossRuns::is_first_choice(int man) const {
  const Vec3 &p = r.his(man), &ball = r.t.ball;
  const auto& squared = r.w.kept->goal(r.up).squared;
  int32_t by = r.ball_man();
  if (!RunRules::is_player(by)) by = r.t.nearest_to_ball;
  int other = kNone;
  for (const int n : r.ordered(squared)) {
    if (n == kNone) return true;
    if (r.mine(n) == by) continue;
    if (n == man) break;
    const Vec3& o = r.his(n);
    if (std::fabs(o.z - ball.z) >= 12.0f && (std::fabs(o.z) <= std::fabs(ball.z) || !r.beside_ball(o)) && other == kNone && r.task(n) != Run::to_cross && !r.runs(n)) other = n;
  }
  if (other == kNone || r.mine(man) == by) return true;
  const Vec3& o = r.his(other);
  const float mine = std::sqrt(squared[i(r.mine(man))]), his = std::sqrt(squared[i(r.mine(other))]);
  return !(mine > his + 7.0f || (r.t.pitch.penalty_area_x - 5.0f > r.up * p.x && r.t.pitch.goal_area_half_width + 5.0f > std::fabs(o.z) && std::fabs(p.z - o.z) < 10.0f && ahead_of(p.x, o.x, 6.0f, r.up)));
}

bool CrossRuns::ends(int man) const {
  const ShapeSight& t = r.t;
  const PitchMeasures& pitch = t.pitch;
  const int32_t he = r.mine(man), stage = r.s.men[i(man)].stage;
  if (t.part != 1 || !r.s.has_ball) return true;
  int32_t by = r.ball_man();
  if (!RunRules::is_player(by)) by = r.s.first_at_ball;
  if (!RunRules::is_player(by)) return true;
  const Vec3 &p = r.his(man), &ball = t.ball;
  if (stage == 7 && r.s.men[i(man)].way_left < 0.5f) return true;
  if (r.m.players[i(by)].kicks_to == he && kicks_in_play(r.s.men[i(by % kShapeMen)].next_action) && r.s.men[i(by % kShapeMen)].next_action != 10) return false;
  if (r.through_for(man, true) || r.cross_for(man)) return false;
  if (runs_back(man) || cross_is_off(man)) return true;
  const int32_t lasted = r.way_lasts(man);
  if (static_cast<uint32_t>(lasted) < static_cast<uint32_t>(t.rate)) return false;
  if (r.comes_short(man)) return true;
  if (static_cast<uint32_t>(lasted) > static_cast<uint32_t>(r.w.frames(3.0f)) && !r.may_cross(man) && wing_share(pitch, ball, 10.0f) <= 0.0f) return true;
  if ((stage >= 9 && r.others_run_there(man)) || !is_first_choice(man) || r.lies(man)) return true;
  if (kicks_in_play(r.w.walker(by).action)) return false;
  const float squared = level_squared(p, ball), x = r.ball_up();
  const Vec3 step = r.w.expected(he);
  const bool goes_in = std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z) >= r.w.metres_at(32.7f) && angle(r.w.moves_to(he), r.w.up_way()) <= 110.0f;
  if (!goes_in && squared <= 196.0f && pitch.goal_area_half_width + 2.0f > std::fabs(p.z) && ahead_of(r.up * pitch.goal_area_x, p.x, -1.5f, r.up)) return true;
  if (squared < 100.0f && ahead_of(ball.x, p.x, 0.0f, r.up) && pitch.goal_area_half_width + 5.0f > std::fabs(ball.z) && x > pitch.penalty_area_x) return true;
  if (pitch.penalty_mark_x + 3.0f > x) {
    int men = 0;
    for (int n = 0; n < kShapeMen; ++n) men += r.on_pitch(n) && orders[i(n)].task == Run::to_cross;
    if (r.wanted_in_box() < men && r.post(man) == CrossPost::behind) return true;
  }
  return r.role(man) <= Role::defensive_midfielder && r.before.sent_forward != he && pitch.penalty_area_x - 12.0f > x && ahead_of(ball.x, p.x, 10.0f, r.up);
}

}  // namespace pes::match
