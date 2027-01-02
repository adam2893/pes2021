// Where a man goes who runs into the box, and by which way. Source: PES2021.exe 1.01.00, the functions of the stages that 0x14098DF70 calls.
#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/run_into_box_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
void lay(RunOrder& order, std::initializer_list<Vec3> corners, bool bends = false) {
  order.corners = static_cast<int32_t>(corners.size()), order.corner = {}, order.bends = bends, order.keeps_way = false, order.arrives_by = -1.0f;
  std::ranges::copy(corners, order.corner.begin());
}
}  // namespace

// 0 to 1: the man with the ball is about to play it in. 0x140987D30
float BoxRun::kick_is_near() const {
  const int32_t by = t.holder;
  if (!is_player(by)) return 0.0f;
  const float x = ball_along(), edge = pitch.penalty_area_x, before = std::fabs(x - edge);
  const float passed = x > along() ? 1.0f : ramp_down(std::fabs(own.x - ball.x), 8.0f, 14.0f), deep = x > edge - 8.0f ? 1.0f : ramp_down(before, 10.0f, 16.0f);
  const float at_edge = x > edge - 2.0f ? 1.0f : ramp_down(before, 2.0f, 5.0f), turned = ramp_down(off_up(w.on_pitch(by).facing), 45.0f, 90.0f);
  float free = 1.0f;
  for (const Neighbour& q : w.pitch->near[at(by)][at(1 - t.side)]) {
    if (!is_player(q.player) || !w.on_pitch(q.player).takes_part) continue;
    if (q.distance_squared > 25.0f) break;
    if (q.distance_squared <= 1.69f || in_fan(w.place(q.player), ball, w.kept->to_goal(by, up), 80.0f, 6.0f, 0.0f)) free = ramp_down(std::sqrt(q.distance_squared), 2.0f, 5.0f);
  }
  return std::max(((deep * passed) * turned) * free, at_edge);
}

// 0x140991710
void BoxRun::come_up(RunOrder& order) {
  m.chosen = now;
  const Cells cells = without(places(), b.cells->in_box({their_line - up, 0.0f, 0.0f}, 2.0f, pitch.penalty_area_half_width + pitch.penalty_area_half_width));
  if (!cells.empty()) {
    order.target = b.cells->centre(best(cells));           // the original takes the cell -1 when none is good enough
    m.goes_past = m.goes_behind = false;
  } else {
    order.target = {(std::fabs(their_line) > pitch.goal_area_x ? up * pitch.goal_area_x : their_line) - (up + up), 0.0f, own.z};
  }
}

// Before the box, level with the last line or a little behind it, and nearer to it the sooner the ball comes. 0x140991D50
void BoxRun::wait(RunOrder& order) {
  const float near = kick_is_near() * 100.0f, before = (near * 0.3f) / 100.0f - 0.8f;
  Vec3& to = order.target;
  if (std::abs(now - m.chosen) < w.frames(0.3f)) {
    to = m.target;
    if (ahead(their_line, to.x, before)) to.x = up * before + their_line;
    return;
  }
  const bool behind = m.post == CrossPost::behind;
  const float edge = pitch.penalty_area_x, away = sign(ball_now.z) * -1.0f, keeps = behind ? -5.5f : -3.0f;
  to.x = up * edge;
  if (behind) to.x = to.x - up * 5.5f;
  if (!ahead(their_line, to.x, keeps)) to.x = up * keeps + their_line;
  if (up * to.x > pitch.penalty_mark_x) to.x = up * pitch.penalty_mark_x;
  int goes = 0;
  for (int n = 0; n < kShapeMen; ++n) goes += r.on_pitch(n) && goes_in_too(n);
  if (goes <= 1) to.z = away * 1.7f;
  else if (m.post == 0 || m.post == 3) to.z = away + away;
  else if (m.post == 1 || m.post == 2) to.z = (pitch.goal_area_half_width - 3.0f) * away;
  else to.z = away * 5.0f;
  m.waits_there = m.waits_there != 0 || level_squared(own, to) < 4.0f;
  if (m.waits_there != 0) {                  // now he moves about, where nobody else is
    constexpr float kReach = 4.0f, kAllAround = 180.0f, kAnywhere = 100.0f;
    const auto around = [&](const Vec3& place) { return b.cells->in_ring(place, 0.0f, kReach, 0.0f, kAllAround, -kAnywhere, kAnywhere); };
    Cells cells = around(to);
    for (int n = 0; n < kShapeMen; ++n) {
      if (n == man) continue;
      const Vec3 &his = r.his(n), &end = way_end(r.mine(n));
      if (level(own, end) > level(his, end)) cells = without(cells, around(end));
      cells = without(cells, around(his));
    }
    if (!cells.empty()) to = b.cells->centre(cells[static_cast<size_t>(now % static_cast<int32_t>(static_cast<uint8_t>(cells.size())))]), m.chosen = now;
  }
  if (ahead(their_line, to.x, before)) to.x = up * before + their_line;
  if (behind) {
    const float from_edge = edge - (3.0f - (near * 3.0f) / 100.0f);
    if (up * to.x > from_edge) to.x = from_edge * up;
    if (ahead(their_line, to.x, -4.0f)) to.x = their_line - up * 4.0f;
  } else if (const float least = (near * 0.79999995f) / 100.0f - 2.0f; !ahead(their_line, to.x, least)) {
    to.x = up * least + their_line;
  }
  if (goes <= 1 && std::fabs(to.z) > pitch.goal_area_half_width && sign(to.z) != sign(ball_now.z)) to.z = sign(ball_now.z) * pitch.goal_area_half_width;
}

// 0x14098F130
void BoxRun::go_into_gap(RunOrder& order) {
  constexpr float kThere = 0.16f;
  if (m.began == now) m.gap_side = sign(m.gap.z - own.z);
  Vec3& to = order.target = m.target;
  if (const std::optional<Vec3> found = gap(m.gap_side, true)) m.gap = *found, to = {up * pitch.goal_area_x, 0.0f, m.gap.z};
  const Vec3 from = soon(0.2f);
  if (ahead(from.x, m.gap.x, 0.6f)) {
    if (level_squared(m.gap, to) <= kThere) lay(order, {from, m.gap}, true);
    else lay(order, {from, m.gap, to}, true);
    return;
  }
  if (level_squared(from, to) <= kThere) {
    to = from, to.x = up * 1.5f + to.x;
    if (up * to.x > pitch.goal_area_x + 2.0f) to.x = (pitch.goal_area_x + 2.0f) * up;
    if (level_squared(from, to) <= kThere) return;
  }
  lay(order, {from, to}, true);
}

// From the side he runs along the goal first, and then in. 0x14098E900
std::optional<Vec3> BoxRun::turn_in(const Vec3& to) const {
  const float dz = std::fabs(own.z - to.z), dx = std::fabs(own.x - to.x);
  if (pitch.goal.half_width > std::fabs(own.z) || sign(own.z) != sign(ball.z) || dz < 2.5f || sign(to.z - own.z) == sign(ball.z - own.z) || along() > up * to.x || dx < 3.0f) return {};
  if (sign(to.z) != sign(ball.z) && std::fabs(to.z) > 1.0f && dz > 7.0f) return {};
  if ((dz > 7.5f && dx > 6.0f) || (off_up(direction(own, to)) < 55.0f && dx > 12.0f && pitch.penalty_area_x > along())) return {};
  const Vec3 from = soon(0.3f);
  const float share = std::max(0.2f, ramp_down(dz, 2.5f, 10.0f)), x = up * from.x > along() ? from.x : own.x;
  const Vec3 corner{between(x, to.x, share * 100.0f), 0.0f, to.z};
  if (level_squared(corner, to) < 0.2f || level_squared(from, to) < 0.2f) return {};
  return corner;
}
// When the place and the ball are not on the same side of him he comes to it straight up the pitch, and otherwise turned from there towards the ball.
float BoxRun::arrives_by(const Vec3& from, const Vec3& to) const {
  if (sign(to.z - from.z) == sign(ball.z - from.z) && std::fabs(from.x - to.x) <= 3.5f) return -1.0f;
  const float side = sign(turn(up_way, direction(from, ball)));
  return sign(turn(up_way, direction(from, to))) == side ? up_way : wrapped_degrees(side * 45.0f + up_way);
}
// 0x1409912D0
void BoxRun::go_in(RunOrder& order, bool anew) {
  order.target = chosen_place(anew);
  if (m.chosen != now) {
    order.keeps_way = true;
    return;
  }
  Vec3 from = soon(0.3f);
  if (!ahead(own.x, from.x, -0.5f)) from.x = own.x - up * 0.5f;
  if (level_squared(from, order.target) < 0.0001f) return;
  const std::optional<Vec3> corner = turn_in(order.target);
  if (corner) lay(order, {from, *corner, order.target});
  else lay(order, {from, order.target});
  order.arrives_by = arrives_by(from, order.target);
  if (would_turn(order.target)) m.refused = now;
}

// The way round whoever looks after him. 0x140988240
float BoxRun::past_marker_way() const {
  if (!is_player(marker)) return 0.0f;
  const float aside = ball.z <= 0.0f ? 180.0f : 0.0f, way = turned_towards(to_marker(), aside, 30.0f);
  const float off = sign(turn(up_way, way)) != sign(turn(up_way, direction(own, ball))) ? up_way : way;
  return off_up(off) < 22.0f ? turned_towards(up_way, aside, 22.0f) : off;
}
// 0x1409885C0
Vec3 BoxRun::past_marker() const {
  const float way = past_marker_way(), x = (pitch.goal_area_x + 2.0f) * up;
  return ways_cross({x, 0.0f, 200.0f}, {x, 0.0f, -200.0f}, own, on_from(own, way, 100.0f)).value_or(on_from(own, way, 15.0f));
}

// The middle between whoever looks after him and the next one of the others, on one side or, if `also_other` is not set, on the other. 0x140985B70
std::optional<Vec3> BoxRun::gap(float side, bool also_other) const {
  if (!is_player(marker)) return {};
  const Vec3 &his = marker_place(), from = soon(0.2f);
  const auto& by_goal = w.kept->goal(up).along;
  const auto others = r.ordered_others(by_goal);
  const float most = ramp_up(along(), pitch.penalty_area_x, pitch.penalty_mark_x + 2.0f) * 40.0f + 30.0f, half = pitch.goal.half_width, line = pitch.goal_area_half_width, to_ball = ball.z - own.z;

  const auto neighbour = [&](float to_side, float behind) {
    int32_t found = kNobodyInShape;
    float least = 100000.0f;
    for (const int32_t q : others) {
      if (!is_player(q)) break;
      if (q == marker || q == w.their_keeper) continue;
      const Vec3& place = w.place(q);
      const bool past = along() > up * place.x;
      if (past && std::fabs(own.x - place.x) > behind) break;
      const float dz = std::fabs(his.z - place.z);
      if (dz < 1.5f || dz > 14.0f || sign(place.z - his.z) != to_side || !ahead(their_back, place.x, -5.0f) || (past && std::fabs(own.x - place.x) > 0.6f)) continue;
      if (least > dz) least = dz, found = q;
    }
    return found;
  };
  const auto middle = [&](int32_t q) {
    const Vec3& place = w.place(q);
    Vec3 to{up * place.x > up * his.x ? place.x : his.x, 0.0f, ((place.z - his.z) * 50.0f) / 100.0f + his.z};
    if (std::fabs(to.x - own.x) <= 3.0f && up * to.x <= pitch.goal_area_x - 5.0f) {
      to.x = r.line_at_pass(man);
      if (ahead(their_back, to.x, 2.0f)) to.x = (up + up) + their_back;
    }
    return to;
  };
  const auto taken = [&](const Vec3& to, float to_side) {
    bool any = false;
    for (const int n : r.ordered(by_goal)) {
      if (n == RunRules::kNone || n == man || (!r.runs(n) && !goes_in_too(n))) continue;
      if (!ahead(their_back, r.his(n).x, -7.0f)) break;
      const float dz = r.his(n).z - own.z;
      any = any || (sign(dz) == to_side && std::fabs(dz) <= 15.0f && std::fabs(r.run_end(n).z - to.z) <= 8.0f);
    }
    return any;
  };

  if (const int32_t q = neighbour(side, 2.0f); is_player(q) && std::fabs(w.place(q).z - his.z) >= 5.0f) {
    const Vec3 to = middle(q);
    const float wide = std::fabs(to.z), off = off_up(direction(own, to));
    const bool with_ball = sign(to.z - own.z) == sign(to_ball);
    if (std::fabs(own.z - to.z) >= 1.0f && wide <= line && (sign(to.z) == sign(ball.z) || wide <= line - 2.0f) && (sign(his.z - own.z) != sign(to.z - own.z) || std::fabs(his.z - own.z) <= 1.5f) &&
        (wide <= half + 1.2f || !with_ball) && off <= most && (!with_ball || pitch.penalty_area_x + 2.0f <= up * their_back || off <= 55.0f) && level_squared(from, to) >= 0.36f && !taken(to, side))
      return to;
  }
  if (also_other || std::fabs(own.z) > 9.0f) return {};
  const float other = side * -1.0f;
  const int32_t q = neighbour(other, -1.0f);
  if (!is_player(q) || std::fabs(w.place(q).z - his.z) < 5.0f) return {};
  const Vec3 to = middle(q);
  const float wide = std::fabs(to.z);
  const bool with_ball = sign(to.z - own.z) == sign(to_ball);
  if (r.post(man) == CrossPost::edge && (sign(to.z) == sign(ball.z) || std::fabs(to.z - (sign(ball.z) * 3.0f) * -1.0f) > 2.0f)) return {};
  if (std::fabs(own.z - to.z) < 1.0f || wide > line || (wide > half + 1.2f && with_ball) || off_up(direction(own, to)) > most || level_squared(from, to) < 0.36f || (wide > half && !with_ball) || taken(to, other)) return {};
  return to;
}

// Somebody who is past the line comes back to it before he goes to the side. 0x1409830E0
bool BoxRun::lay_corner(RunOrder& order) const {
  const Vec3& to = order.target;
  if (!r.beyond(man, 0.0f) || off_up(direction(own, to)) < 90.0f) return false;
  const Vec3 corner{to.x, 0.0f, own.z};
  lay(order, {own});                         // all that is left of his way when he need not go by the corner, a fault of the original
  if (level_squared(own, corner) < 0.25f || level_squared(to, corner) < 0.25f) return false;
  lay(order, {own, corner, to});
  return true;
}

void BoxRun::place(RunOrder& order, bool anew) {
  Vec3& to = order.target;
  const auto to_side = [&](float ball_z) { return sign(ball_z); };
  switch (m.stage) {
    case BoxStage::comes_up: come_up(order); break;
    case BoxStage::waits: wait(order); break;
    case BoxStage::crosses_mate: {           // 0x1409926B0
      const bool far = m.post == 3;
      to = {up * pitch.goal_area_x, 0.0f, (far ? to_side(ball_now.z) * -1.0f : to_side(ball_now.z)) * pitch.goal_area_half_width};
      if ((m.post == 1 || far) && (sign(own.z - to.z) != sign(own.z - ball_now.z)) == far)
        lay(order, {own, {((to.x - own.x) * 20.0f) / 100.0f + own.x, own.y, own.z + sign(to.z - own.z) * std::fabs(own.z - to.z)}, to});
      break;
    }
    case BoxStage::drops_back:               // 0x140991B50
      if (std::abs(now - m.chosen) >= 2 * static_cast<int32_t>(t.rate)) {
        m.chosen = now, to = own, to.x = to.x - up * 8.0f;
        lay(order, {own, {((to.x - own.x) * 50.0f) / 100.0f + own.x, 0.0f, own.z - to_side(ball.z) * 3.0f}, to});
      } else {
        to = m.target, order.corners = m.corners, order.bends = m.bends != 0, order.corner = m.corner, order.arrives_by = m.arrives_by;
      }
      break;
    case BoxStage::stands:                   // 0x140991A40
      to = own, to.x -= up, to.z -= to_side(ball.z);
      lay(order, {own, to});
      break;
    case BoxStage::along_line: to = {their_line - up * 2.5f, 0.0f, own.z}; break;       // 0x14098EF90
    case BoxStage::as_told:                  // 0x14098F4A0
      to = m.stage_before == BoxStage::as_told ? m.target : w.men[at(man)].told;
      lay(order, {soon(0.2f), to}, true);
      break;
    case BoxStage::stops:                    // 0x14098F040
      to = on_from(own, w.home_way(), 1.0f);
      lay(order, {own, to});
      break;
    case BoxStage::past_marker:              // 0x140991170
      to = is_player(marker) ? past_marker() : m.target;
      lay(order, {soon(0.2f), to}, true);
      break;
    case BoxStage::into_gap: go_into_gap(order); break;
    case BoxStage::to_goal_line: {           // 0x14098F630
      const float most = pitch.goal.half_width - 1.0f;
      to = {up * pitch.goal.line, 0.0f, most <= std::fabs(own.z) ? most * sign(own.z) : own.z};
      if (level_squared(own, to) >= 0.2f) lay(order, {own, to}, true);
      break;
    }
    case BoxStage::goes_in: go_in(order, anew); break;
    default: break;
  }
}

}  // namespace pes::match
