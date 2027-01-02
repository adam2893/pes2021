// Which place before the goal a man looks for who runs into the box. Source: PES2021.exe 1.01.00, 0x140985940, 0x1409834D0, 0x140989410, 0x140988ED0 and what they call.
#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/run_into_box_rules.h"
#include "match/shape_turnover.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr float kPassSpeed = 23.6111f, kShotSpeed = 20.8333f;      // metres a second of a ball that somebody might cut off
}

// The part of the box that belongs to his post. 0x140985790 with 0x140988D20, 0x1409887A0 and 0x140988B70
BoxRun::Box BoxRun::box() const {
  if (looks_anywhere() || m.post == CrossPost::behind) return whole_box();
  const float side = sign(ball_now.z), half = pitch.goal.half_width;
  const bool far = m.post == 2 || m.post == 3;
  if (m.post > 3 && m.post != CrossPost::edge) return {};
  const bool comes = cross_comes();
  Box out;
  out.deep = !comes ? 6.0f : m.post <= 1 ? 7.0f : 8.0f;
  float x = pitch.goal_area_x - (comes ? 4.5f : 6.5f);
  if (const float with_ball = ball_along() + 1.0f; with_ball > out.deep * 0.5f + x) x = std::min(pitch.goal_area_x, with_ball) - out.deep * 0.5f;
  out.middle.x = up * x;
  if (m.post == CrossPost::edge) {
    out.middle.z = -side * (((pitch.goal_area_half_width - half) * 50.0f) / 100.0f + half), out.wide = 3.0f;
  } else if (far) {
    out.middle.z = ((m.post == 3 ? pitch.goal_area_half_width : 1.5f) * side) * -1.0f, out.wide = m.post == 3 ? 11.0f : 14.0f;
  } else {
    const float z = pitch.goal_area_half_width - 4.5f;
    out.middle.z = (m.post == 1 ? z : z - 1.5f) * side, out.wide = 10.0f;
  }
  return out;
}
// 0x1409889E0
BoxRun::Box BoxRun::whole_box() const {
  const bool anywhere = looks_anywhere();
  const float from = pitch.penalty_area_x, to = anywhere || cross_comes() ? pitch.goal_area_x : pitch.goal_area_x - 2.5f;
  return {{(to - (to - from) * 0.5f) * up, 0.0f, 0.0f}, (to - from) + 1.0f, anywhere ? 20.0f : 16.0f};
}
// Its cells with the most room. 0x140985940
Cells BoxRun::places() const {
  const Box part = box();
  const Cells all = b.cells->in_box(part.middle, part.deep, part.wide);
  int most = 0;
  for (const int16_t cell : all) {
    const int room = b.cells->room[at(cell)];
    most = std::max(most, room == 255 ? 100 : room);
  }
  return b.cells->with_room(all, std::max(most - 10, 0));
}

// 0x140644FE0
bool BoxRun::sees_way_past() const {
  if (!is_player(t.holder) && !is_player(t.receiver)) return false;
  const float edge = pitch.penalty_area_x, wide = std::fabs(ball.z);
  if (edge + 2.0f > ball_along() || (pitch.penalty_area_half_width > wide && std::fabs(own.z - ball.z) < 10.0f) || off_up(direction(ball, own)) < 75.0f || !is_player(marker)) return false;
  const Vec3& his = marker_place();
  if (!in_fan(his, own, up_way, 90.0f, 7.0f, 0.0f) && !in_fan(his, own, up_way, 120.0f, 5.0f, 0.0f)) return false;
  if (pitch.goal_area_x - 5.0f > along()) {
    const float to_him = turn(up_way, direction(own, his)), to_ball = turn(up_way, direction(own, ball));
    if (sign(to_him) == sign(to_ball) && std::fabs(to_him) > 30.0f) return false;
  }
  if (edge + 1.0f <= along() && std::fabs(own.z) > pitch.goal.half_width && sign(own.z) == sign(ball.z)) return std::fabs(his.z) <= std::fabs(own.z) && off_up(to_marker()) >= 35.0f;
  return true;
}
// 0x140645470
bool BoxRun::sees_way_behind() const {
  if (!is_player(t.holder) && !is_player(t.receiver)) return false;
  if (r.task(man) != Run::chance && r.task(man) != Run::to_cross) return false;
  const float edge = pitch.penalty_area_x, x = along();
  if (edge + 2.0f > ball_along() || edge + 1.0f > x || x > pitch.goal_area_x - 2.0f) return false;
  if (pitch.penalty_area_half_width > std::fabs(ball.z) && std::fabs(own.z - ball.z) < 10.0f) return false;
  if (sign(own.z) != sign(ball.z) || off_up(direction(ball, own)) < 75.0f || !is_player(marker) || pitch.goal.half_width > std::fabs(own.z)) return false;
  const Vec3 &end = way_end(me), &his = marker_place();
  if (off_up(direction(own, end)) > 15.0f && sign(ball.z - own.z) != sign(end.z - own.z)) return false;
  if (level_squared(own, end) < 4.0f) return false;
  const float off = off_up(to_marker());
  if (off > 35.0f && std::fabs(own.z) > std::fabs(his.z) && std::fabs(own.z - his.z) > 1.0f) return false;
  return off <= 110.0f && metres_to(marker) <= 72.25f && w.metres_at(22.5f) * 1.2f <= speed;
}
// 0x14098C240
bool BoxRun::holder_is_closed() const {
  const float line = pitch.goal_area_x, x = ball_along();
  if (line - 4.0f > x) return false;
  if (!r.beyond(man, -8.0f) && !ahead(their_back, own.x, -8.0f) && off_up(direction(ball, own)) < 120.0f) return false;
  if (std::fabs(own.z - ball.z) > 28.0f || (std::fabs(own.x - ball.x) > 15.0f && line > x) || ahead(ball.x, own.x, -2.5f) || std::fabs(own.z) > pitch.goal_area_half_width + 5.0f) return false;
  const int32_t by = w.at_ball;
  if (!is_player(by) || (off_up(w.on_pitch(by).facing) > 65.0f && line - 2.5f > x) || !r.guarded(by, up_way, 160.0f, 7.0f, true)) return false;
  const Vec3& from = w.place(by);
  for (const Neighbour& q : w.pitch->near[at(by)][at(1 - t.side)]) {
    if (!is_player(q.player) || !w.on_pitch(q.player).takes_part || q.player == w.their_keeper) continue;
    if (q.distance_squared > 42.25f) return false;
    const Vec3& his = w.place(q.player);
    if (sign(his.z) == sign(ball.z) && std::fabs(his.z) > std::fabs(ball.z)) continue;
    const float dx = std::fabs(from.x - his.x);
    if (ahead(from.x, his.x, -0.4f) && dx < 3.5f) return false;
    if (up * his.x > up * from.x) continue;
    if ((dx < 2.0f && std::fabs(from.z - his.z) > 0.6f) || in_fan(his, from, up_way, 140.0f, 6.5f, 0.0f) || in_fan(his, from, up_way, 160.0f, 4.0f, 0.0f)) return true;
  }
  return false;
}

// For who runs to the far side: before the near post he goes only where the one who runs to that is not, and where he himself is sooner by far. 0x1409832C0
bool BoxRun::suits_far_post(const Vec3& cell) const {
  if (sign(cell.z) != sign(ball.z)) return true;
  if (std::fabs(cell.z) > pitch.goal.half_width || pitch.goal_area_x - 2.0f > std::fabs(cell.x) || off_up(direction(own, cell)) > 80.0f) return false;
  const int mate = mate_at_post();
  if (mate == RunRules::kNone) return true;
  return level_squared(r.his(mate), cell) >= 36.0f && runs_there(man, cell) + w.frames(0.7f) <= runs_there(mate, cell);
}
// He would have to turn sharply for it; always true in the first frame of a stage. 0x14098D900
bool BoxRun::would_turn(const Vec3& to) const { return m.began == now || std::fabs(turn(direction(own, to), direction(own, way_end(me)))) >= 65.0f; }

// What does not change from one cell to the next.
struct BoxRun::Search {
  Vec3 from, goal;                           // where the ball would go in, and the middle of the goal
  bool past = false, behind = false, closed = false;
  float home = 0, aside = 2;
  std::array<int32_t, 4> others{kNobodyInShape, kNobodyInShape, kNobodyInShape, kNobodyInShape};     // who else of the team runs in
  std::optional<float> keeps_from;           // a place across the pitch that he leaves to somebody
};
BoxRun::Search BoxRun::search() const {
  Search his;
  const float side = sign(ball_now.z), half = pitch.goal.half_width, wide = std::fabs(own.z);
  his.from.x = his.goal.x = up * pitch.goal.line;
  if (has_mate_at_post()) his.from.z = m.post == 1 ? side * half : m.post == 3 ? (side * half) * -1.0f : 0.0f;
  else his.from.z = m.post == 0 ? (half + 1.5f) * side : m.post == 2 ? ((half + 1.5f) * side) * -1.0f : 0.0f;
  his.past = sees_way_past(), his.behind = !his.past && sees_way_behind(), his.closed = holder_is_closed(), his.home = w.home_way();
  if (wide > pitch.goal_area_half_width) his.aside = (wide + 2.0f) - pitch.goal_area_half_width;
  size_t count = 0;
  for (int n = 0; n < kShapeMen && count < his.others.size(); ++n)
    if (n != man && r.on_pitch(n) && goes_in_too(n)) his.others[count++] = r.mine(n);
  if (const int mate = mate_at_post(); mate != RunRules::kNone && (m.post == 1 || m.post == 3) && stage_of(mate) == BoxStage::goes_in) his.keeps_from = way_end(r.mine(mate)).z;
  return his;
}

std::optional<BoxRun::Worth> BoxRun::worth(const Vec3& c, const Search& his) const {
  const float run = w.metres_at(22.5f), from_ball = level_squared(c, ball), way = direction(own, c), off = off_up(way), to_side = std::fabs(c.z - ball.z), line = pitch.goal_area_half_width;
  const bool anywhere = looks_anywhere(), goes_up = speed > run && off_up(moves) < 90.0f;
  if (from_ball < 100.0f && (to_side < 4.0f || std::fabs(c.z) > 3.0f)) return {};
  if ((pace_now >= 3 && doing == kRuns && off > 80.0f) || (goes_up && off > 90.0f)) return {};
  if (pace_now >= 2 && std::abs(now - m.refused) < w.frames(1.5f) && would_turn(c)) return {};
  if (level_squared(c, his.goal) >= 196.0f || (m.post == 2 && !suits_far_post(c))) return {};
  Worth out;
  int& points = out.points;
  points = static_cast<int>(square(ramp_down(std::fabs(c.x - his.from.x), 5.0f, 17.0f)) * 60.0f + square(ramp_down(std::fabs(turn(his.home, direction(his.from, c))), 25.0f, 60.0f)) * 40.0f);
  if (from_ball < 400.0f)
    for (int32_t q = (1 - t.side) * kShapeMen, end = q + kShapeMen; q < end; ++q)
      if (w.on_pitch(q).takes_part && q != w.their_keeper && level_squared(w.place(q), c) <= 625.0f && cuts_way(ball, c, own, w.place(q), kPassSpeed, t.rate) >= 0.0f) {
        points -= 10;
        break;
      }
  if (his.past || his.behind) {
    const Vec3& q = marker_place();
    const float his_side = std::fabs(q.z - ball.z), apart = std::fabs(c.z - q.z);
    if (his.past && !(apart <= 1.5f && std::fabs(turn(to_marker(), way)) <= 40.0f) && his_side > to_side && pitch.goal.half_width + 2.0f > std::fabs(c.z) && to_side > 15.0f && up * c.x > along() &&
        up * c.x >= up * q.x)
      out.past = true, points += 100;
    if (his.behind && apart > 2.0f && to_side > his_side && pitch.goal.half_width > std::fabs(c.z) && off < 55.0f) {
      const float far = level(own, c) + 2.0f;
      if (!(off <= 15.0f && in_fan(q, own, up_way, 44.0f, far, 0.0f)) && !(r.guarded(me, way, 70.0f, far, false) && !in_fan(q, own, way, 70.0f, far, 0.0f)))
        out.behind = true, points = static_cast<int>((ramp_up(apart, 2.0f, 5.0f) * 50.0f + 100.0f) + static_cast<float>(points));
    }
  }
  if (his.closed && line >= std::fabs(c.z) && his.aside > std::fabs(own.z - c.z) && (up * c.x > ball_along() || up * c.x > pitch.goal_area_x - 1.5f)) points += 50;
  if (!anywhere && from_ball > 1156.0f) points -= 10;
  if (!anywhere)
    for (const int32_t q : his.others) {
      if (!is_player(q)) break;
      if (metres_to(q) > 144.0f) continue;
      const Vec3 &at_him = w.place(q), &end = way_end(q);
      const float goes = direction(at_him, end);
      if (in_fan(c, at_him, goes, 30.0f, level(at_him, end) + 2.0f, 0.0f)) points -= 15;
      if (m.post == CrossPost::behind && level_squared(end, c) <= 49.0f && std::fabs(c.x - end.x) <= 5.0f && std::fabs(c.z - end.z) <= 3.5f &&
          (std::fabs(turn(way, goes)) <= 15.0f || sign(turn(up_way, goes)) == sign(turn(up_way, way)) || sign(end.z - at_him.z) == sign(own.z - at_him.z)))
        points -= 30;
    }
  if (his.keeps_from && std::fabs(*his.keeps_from - c.z) < 8.0f) points -= 30;
  if (sign(ball.z) == sign(c.z)) points += static_cast<int>(ramp_down(std::fabs(ball.z - c.z), 5.0f, 12.0f) * -50.0f);

  const float more = m.post == CrossPost::behind ? 2.0f : 0.0f;
  for (int n = 0; n < kShapeMen; ++n) {      // also who is not on the pitch any more, a fault of the original
    const Vec3& mate = r.his(n);
    if (n == man || up * mate.x <= pitch.penalty_area_x - 6.0f || pitch.penalty_area_half_width <= std::fabs(mate.z)) continue;
    if (square(more + 2.0f) >= level_squared(mate, c)) return {};
    if (goes_in_too(n)) {
      const Vec3& end = way_end(r.mine(n));
      if (level_squared(own, end) + 3.5f > level_squared(mate, end) && square(more + 3.5f) >= level_squared(end, c)) return {};
    } else if (is_run(r.task(n), 0)) {
      const Vec3 end = r.run_end(n);
      if (level(own, end) + 3.5f > level(c, end) && square(more + 3.5f) >= level_squared(end, c)) return {};
    }
  }
  if (off_up(moves) < 85.0f && speed > run && off > 92.0f) points -= 20;
  return out;
}

// 0x1409834D0
int BoxRun::best(const Cells& cells) {
  const Search his = search();
  int found = -1, most = 0;
  for (const int16_t cell : cells) {
    const Vec3 c = b.cells->centre(cell);
    const std::optional<Worth> value = worth(c, his);
    if (!value || value->points < most) continue;
    if (value->points == most && found >= 0) {             // the nearer one, and rather the one he goes to already
      const Vec3 before = b.cells->centre(found);
      const auto same = [&](const Vec3& v) { return v.x == m.target.x && v.y == m.target.y && v.z == m.target.z; };
      const float far = level(own, c) + (same(c) || level_squared(c, m.target) < 4.0f ? -5.0f : 0.0f), far_before = level(own, before) + (same(before) ? -5.0f : 0.0f);
      if (!(far_before > far)) continue;
    }
    found = cell, most = value->points, m.goes_past = value->past, m.goes_behind = value->behind;
  }
  return found;
}

// 0x14098DA40
bool BoxRun::may_choose(bool anew) const {
  if (m.chosen == 0 || m.stage != BoxStage::goes_in) return true;
  if (broke_away(2.0f)) return false;
  int32_t wait = w.frames(0.4f);
  if (m.turns_in != 0) wait = w.frames(1.8f);
  else if (m.goes_behind != 0 || m.gets_free != 0) wait = w.frames(1.0f);
  else if (m.goes_past != 0 && (sees_way_past() || sees_way_behind())) wait = w.frames(0.8f);
  const Vec3& end = way_end(me);
  const auto goes_there_first = [&](int n) { // somebody else has the same place before him, and is nearer to it
    if (goes_in_too(n)) return stage_of(n) == BoxStage::goes_in && level_squared(end, way_end(r.mine(n))) <= 12.25f && r.s.men[at(n)].way_left <= way_left();
    if (!is_run(r.task(n), 0)) return false;
    const Vec3 to = r.run_end(n);
    return level_squared(end, to) <= 12.25f && level(r.his(n), to) <= way_left();
  };
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && r.on_pitch(n) && goes_there_first(n)) {
      wait = w.frames(0.1f);
      break;
    }
  if (!anew && std::abs(now - m.chosen) < wait) return false;
  if (is_player(t.holder) && (w.walker(t.holder).action == kLongKick || (t.holder / kShapeMen == t.side && r.s.men[at(t.holder % kShapeMen)].last_order == kCrossWork))) return false;
  return !r.cross_for(man) && !r.through_for(man, true) && !short_pass_for_him() && (m.stage_before == BoxStage::none || w.on_pitch(me).gait != 2);
}

// A place before the goal where whoever looks after him is not. 0x140989410
std::optional<Vec3> BoxRun::away_from_marker() const {
  if (m.post == 2 || since() < w.frames(0.3f) || r.cross_for(man) || r.through_for(man, true) || short_pass_for_him() || !is_player(marker) || pitch.penalty_area_x - 3.0f > along()) return {};
  const Vec3& his = marker_place();
  if (off_up(to_marker()) > 88.0f || level_squared(his, m.target) > 49.0f || (std::fabs(his.z - ball.z) > std::fabs(own.z - ball.z) && std::fabs(own.z - his.z) > 2.0f)) return {};
  const float from_ball = level_squared(own, ball);
  if (!r.guarded(me, up_way, 170.0f, 3.5f, true) && !r.guarded(me, up_way, 110.0f, 5.5f, true) && !r.guarded(me, up_way, 50.0f, 7.5f, true)) {
    bool cut = false;
    for (int32_t q = (1 - t.side) * kShapeMen, end = q + kShapeMen; q < end && !cut && from_ball < 324.0f; ++q)
      cut = w.on_pitch(q).takes_part && cuts_way(ball, m.target, own, w.place(q), kShotSpeed, t.rate) >= 0.0f;
    if (!cut) return {};
  }
  if (from_ball > 625.0f || !is_player(t.holder) || (t.holder == w.at_ball && w.at_ball_frames > t.rate + 0.5f)) return {};

  const Box part = whole_box();
  const Vec3 goal{up * pitch.goal.line, 0.0f, 0.0f};
  const float goes = direction(own, way_end(me)), home = w.home_way();
  const auto taken = [&](const Vec3& c) {
    for (int n = 0; n < kShapeMen; ++n) {
      const Vec3& mate = r.his(n);
      if (n == man || up * mate.x <= pitch.penalty_area_x - 6.0f || pitch.penalty_area_half_width <= std::fabs(mate.z)) continue;
      if (level_squared(mate, c) <= 16.0f) return true;
      if (const Vec3& end = way_end(r.mine(n)); goes_in_too(n) && level_squared(own, end) > level_squared(mate, end) && level_squared(end, c) <= 16.0f) return true;
    }
    return false;
  };
  std::optional<Vec3> found;
  float most = 0;
  for (const int16_t cell : b.cells->with_room(b.cells->in_box(part.middle, part.deep, part.wide), 100)) {
    const Vec3 c = b.cells->centre(cell);
    if (std::fabs(c.z) > pitch.goal.half_width + 1.5f) continue;
    if (m.gets_free != 0 && pace_now >= 2 && would_turn(c) && std::abs(now - m.refused) < w.frames(1.5f)) continue;
    const float way = direction(own, c);
    if (static_cast<float>(pace_now) > per_frame(8.0f, t.rate) && std::fabs(turn(goes, way)) < 40.0f) continue;      // the number of a pace against metres in a frame: a fault of the original
    if (level_squared(c, ball) > 324.0f) continue;
    const float straight = ramp_down(std::fabs(turn(home, direction(goal, c))), 15.0f, 35.0f) * 50.0f, to_goal = level(c, goal);
    if (straight <= 0.0f || to_goal >= 324.0f || std::fabs(own.z - c.z) > std::fabs(ball.z - c.z)) continue;
    const float near = ramp_down(std::sqrt(to_goal), 8.0f, 20.0f) * 50.0f, value = near + straight, squared = level_squared(own, c);       // the root of metres: another one
    if (near <= 0.0f || most > value || squared < 2.5f) continue;
    const float far = std::sqrt(squared);
    if (w.count_in_fan(1 - t.side, own, way, 30.0f, far + 1.5f, 0.0f, true) > static_cast<int32_t>(in_fan(his, own, way, 30.0f, far + 1.5f, 0.0f))) continue;
    if (w.count_in_fan(1 - t.side, ball, direction(ball, c), 60.0f, 6.0f, 0.0f, true) != 0 || w.count_in_fan(t.side, own, way, 30.0f, far + 3.5f, 1.5f, true) != 0 || taken(c)) continue;
    found = c, most = value;
  }
  return found;
}

// 0x140988ED0
Vec3 BoxRun::chosen_place(bool anew) {
  if (!may_choose(anew)) {
    if (m.gets_free != 0) return m.target;
    return away_from_marker().value_or(m.target);
  }
  m.chosen = now, m.goes_past = m.goes_behind = m.gets_free = false;
  if (m.post == 4) return {up * pitch.penalty_mark_x, 0.0f, 0.0f};
  if (const std::optional<Vec3> free = away_from_marker()) {
    m.gets_free = true;
    return *free;
  }
  Vec3 to;
  const Cells cells = places();
  if (const int cell = cells.empty() ? -1 : best(cells); cell >= 0) {
    to = b.cells->centre(cell), m.found = true;
  } else if (m.found != 0) {
    return m.target;
  } else {
    to.x = r.line + up * 10.0f;
    if (std::fabs(to.x) > pitch.goal_area_x) to.x = up * pitch.goal_area_x;
    if (m.post >= 0 && m.post <= 3) to.z = m.post <= 1 ? sign(ball.z) * pitch.goal_area_half_width : -(sign(ball.z) * pitch.goal_area_half_width);
  }
  // Not too near to the ball: he stops where his way comes to it.
  constexpr float kKeeps = 7.5f;
  if (level_squared(to, ball) < kKeeps * kKeeps)
    if (const auto meets = circle_crossings(own, to, ball, kKeeps)) {
      const auto on_way = [&](float share) { return Vec3{own.x + (to.x - own.x) * share, own.y + (to.y - own.y) * share, own.z + (to.z - own.z) * share}; };
      const Vec3 first = on_way(meets->first), second = on_way(meets->second);
      return level_squared(own, second) <= level_squared(own, first) ? second : first;
    }
  return to;
}

}  // namespace pes::match
