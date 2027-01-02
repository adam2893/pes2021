#include "match/walk_to_place.h"

#include <algorithm>
#include <cmath>

#include "match/hold_before_line.h"
#include "match/kick_order.h"
#include "match/pitch_lines.h"
#include "match/shape_helpers.h"
#include "match/walk_pace_rules.h"
#include "math/ramp.h"

namespace pes::match {
using namespace forming;
using math::ramp_down;
using math::ramp_up;

namespace {
constexpr int32_t kCovers = 58, kHoldsShape = 48;   // kinds of work; names guess

// The team names the place itself. It is not asked then whether he joins the attack: what he did in the last frame stays.
bool told_where(const WalkMan& he) { return he.kind == 36 || he.kind == 43; }

// Everything that the steps read again and again.
struct Here {
  const WalkSight& s;
  const ShapeSight& t;
  const TeamShape& shape;
  int man;
  int32_t me;
  const WalkMan& he;
  Vec3 p;
  float up;
  Seat defends;

  Here(const WalkSight& sight, int m)
      : s(sight), t(*sight.team), shape(sight.shape()), man(m), me(sight.player(m)), he(sight.men[at(m)]), p(sight.place(me)), up(t.up), defends(sight.seat(Phase::defending, m)) {}

  bool ahead(float x, float other, float metres) const { return ahead_of(x, other, metres, up); }
  int32_t follows() const { return t.men[at(man)].follows; }
  const TeamLines& own() const { return t.own_lines(); }
  // The second last man of the own team, if it is this man.
  bool is_second_last() const { return t.men[at(man)].rank_from_line == 1; }
  bool covers() const {
    const auto first = std::find_if(t.men.begin(), t.men.end(), [](const ShapeMan& m) { return m.task == kCovers; });
    return first - t.men.begin() == man;
  }
};

// The line of defence drops in time, and the others with it. 0x140950B10, 0x140950890
void drop_line(const Here& h, Vec3& target) {
  const WalkSight& s = h.s;
  const auto [last, second] = last_two(s, h.t.side);
  if (last >= kPlayersOnPitch || second >= kPlayersOnPitch) return;
  const float up = h.up, rate = static_cast<float>(static_cast<int32_t>(h.t.rate));
  if (last == h.me) {
    float x = rate * s.on_pitch(second).velocity.x + s.place(second).x;
    if (up * x > up * h.t.ball_soon.x) x = h.t.ball_soon.x;
    if (up * x > 0.0f) x = 0.0f;
    float behind = 2.0f;
    if (angle(s.home_way(), s.moves_to(second)) < 55.0f) {
      const Vec3 v = s.expected(second);
      behind = ramp_up(std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z), s.metres_at(22.5f) * 0.8f, s.metres_at(12.9f) * 0.8f) * 4.0f + 2.0f;
    }
    const float line = x - up * behind;
    if (up * line > up * target.x) target.x = line;
  }
}
void drop_with_line(const Here& h, Vec3& target) {
  const WalkSight& s = h.s;
  const auto [last, second] = last_two(s, h.t.side);
  if (last >= kPlayersOnPitch || second >= kPlayersOnPitch || last == h.me) return;
  const float up = h.up, x = static_cast<float>(static_cast<int32_t>(h.t.rate) / 6) * s.on_pitch(last).velocity.x + s.place(last).x;
  if (!(up * x <= up * target.x) || h.t.line_pushes) return;
  const float before = x + (up + up), along = up * before;
  const auto& rows = h.shape.rows[0];
  if (!(rows[0].back > along)) return;
  const float gap = rows[0].back - along;
  if (h.defends.row != 0) {
    const float z = up * rows[at(h.defends.row)].back - up * gap;
    if (up * target.x > up * z) target.x = z;
  } else if (up * target.x > along) {
    target.x = before;
  }
}

// He who looks after somebody of the others while his team attacks keeps to the side of the goal. 0x140953FA0
void stay_by_opponent(const Here& h, Vec3& target) {
  const int32_t follows = h.follows();
  if (follows >= kPlayersOnPitch) return;
  Vec3 by = h.s.place(follows);
  const float back = h.own().back, apart = h.ahead(back, by.x, 0.0f) ? std::fabs(back - by.x) : 0.0f;
  go(by, math::wrapped_degrees(math::wrapped_degrees(h.s.kept->from_goal(follows, -h.up) + 180.0f)), 4.0f);
  const float share = apart > 0.0f ? (apart < 14.0f ? (apart - 14.0f) / -14.0f : 0.0f) : 1.0f;
  target.z = between(target.z, by.z, share * 100.0f);
}

// Right after the ball is in play a centre back does not go past the man who is to bring it forward. 0x1409506E0
void wait_for_first_pass(const Here& h, Vec3& target) {
  const ShapeSight& t = h.t;
  if (t.part != 1 || static_cast<uint32_t>(h.s.play_frames) > 4 * static_cast<uint32_t>(t.rate) || !t.has_ball || h.shape.roles[at(h.man)] != Role::centre_back) return;
  constexpr int32_t kBuildsUp = 34;
  float most = 1000.0f;
  int nearest = kShapeMen;
  for (int k = 0; k < kShapeMen; ++k) {
    const ShapeMan& m = t.men[at(k)];
    if (m.rank_from_line == 0 || m.rank_from_line >= nearest || !m.on_pitch || m.task != kBuildsUp) continue;
    nearest = m.rank_from_line, most = h.up * h.s.place(t.player(k)).x;
  }
  if (h.up * target.x > most) target.x = h.up * most;
}

// He stays with whom he looks after: no bend that lets him go. Of two ways that the original asks this in, the same words.
bool keeps_to_opponent(const Here& h) {
  const int32_t follows = h.follows();
  if (follows >= kPlayersOnPitch) return false;
  const bool told = h.t.told(14, follows);
  if (!h.he.marks_closely && !told) return false;
  const Vec3& other = h.s.place(follows);
  if (!(h.up * other.x > h.up * h.p.x)) return false;
  if (sign(h.p.z) == sign(other.z) && std::fabs(h.p.z) > std::fabs(other.z)) return true;
  return told || h.s.set_on == follows;
}
bool off_the_pitch(const Here& h) { return std::fabs(h.p.z) > h.t.pitch.half_width || std::fabs(h.p.x) > h.t.pitch.goal.line; }

using Via = std::optional<Vec3>;
// The bend at `share` percent between the target and a point so much of the way along and across; none where it would be no bend.
Via bend_at(const Here& h, const Vec3& target, float along, float across, float share) {
  const float dx = target.x - h.p.x, dz = target.z - h.p.z;
  const Vec3 bend{between(target.x, along * dx + h.p.x, share), 0.0f, between(target.z, (dz < 0.0f ? -1.0f : 1.0f) * across * std::fabs(dz) + h.p.z, share)};
  if ((h.p.x == bend.x && h.p.z == bend.z) || (target.x == bend.x && target.z == bend.z)) return {};
  return bend;
}

// On his way back without the ball he first makes up the metres, then goes to the side. 0x140517740
Via back_before_aside(const Here& h, const Vec3& target) {
  const ShapeSight& t = h.t;
  const float along = h.up * h.p.x;
  if (t.has_ball || off_the_pitch(h) || t.since_kick_off < 6 * static_cast<uint32_t>(t.rate) || !(std::fabs(h.p.z - target.z) >= 4.0f)) return {};
  if (along + 1.0f > h.up * target.x || along + 1.0f > h.up * h.shape.places[at(h.man)].x || keeps_to_opponent(h) || h.up * t.ball.x <= along + 5.0f) return {};
  const float x = h.is_second_last() ? 0.9f : 0.7f, z = h.is_second_last() ? 0.1f : 0.3f;
  if (std::fabs(target.x - h.p.x) / std::fabs(target.z - h.p.z) > x / z) return {};
  return bend_at(h, target, x, z, ramp_down(along - h.up * h.own().offside, 2.0f, 5.0f) * 100.0f);
}

// The same for one who has a task, unless a man of his own is between the ball and the goal already. 0x140516F20
Via back_with_task(const Here& h, const Vec3& target) {
  const ShapeSight& t = h.t;
  const WalkSight& s = h.s;
  const float along = h.up * h.p.x, box = t.pitch.penalty_area_x;
  if (t.has_ball || t.men[at(h.man)].steered || off_the_pitch(h) || (-box > along && level_squared(h.p, target) <= 25.0f) || keeps_to_opponent(h)) return {};
  if (h.is_second_last() && h.shape.rows[0][0].back > along) return {};
  const int32_t danger = t.holder < kPlayersOnPitch ? t.holder : t.other_nearest;
  if (danger >= kPlayersOnPitch) return {};
  const Vec3& from = s.place(danger);
  if (h.up * t.ball.x > h.up * h.own().offside + 5.0f || t.holder < kPlayersOnPitch) {
    for (const Neighbour& n : s.pitch->near[at(danger)][at(t.side)]) {
      if (n.player >= kPlayersOnPitch || !s.on_pitch(n.player).takes_part) continue;
      if (n.distance_squared > 100.0f) break;
      const int32_t task = t.men[at(n.player % kShapeMen)].task;
      if ((task == 5 || task == 53 || task == kCovers) && angle(direction(from, s.place(n.player)), s.home_way()) < 60.0f) return {};
    }
  }
  const float across = std::fabs(target.z - h.p.z);
  if (std::fabs(h.p.z - target.z) < 4.0f || h.up * target.x > along - 3.0f) return {};
  const float by_apart = h.covers() ? ramp_up(std::fabs(from.x - h.p.x), 2.0f, 5.0f) : 1.0f;
  if (std::fabs(target.x - h.p.x) / across > 2.3333333f) return {};
  return bend_at(h, target, 0.7f, 0.3f, ramp_up(along, -box, 15.0f - box) * by_apart * 100.0f);
}

// He may go behind the last line: first along it, until he may not be caught offside. 0x140951470
Via along_offside_line(const Here& h, const Vec3& target, bool joins) {
  constexpr int32_t kBreaksThrough = 32;
  if (!joins || !may_run_past(h.s, h.man, target) || !beyond_line(h.s, h.man, -0.2f) || h.s.keeps_from_line || h.he.kind == kBreaksThrough) return {};
  const float line = offside_line_soon(h.s, h.s.frames(1.5f));
  const float near = ramp_up(std::fabs(line - h.p.x), 0.0f, 0.9f);
  const float share = std::fmax(std::fmax(0.1f, ramp_up(std::fabs(h.p.z - target.z), 2.0f, 10.0f)), near * near) * 100.0f;
  Vec3 bend = target;
  if (bend.x * h.up > h.up * line) bend.x = between(bend.x, line, share);
  bend.z = between(bend.z, h.p.z, share);
  if (std::fabs(h.p.z - bend.z) > 5.0f) bend.z = sign(bend.z - h.p.z) * 5.0f + h.p.z;
  if (const float side = h.t.pitch.half_width - 1.0f; std::fabs(bend.z) > side) {
    if (std::fabs(h.p.x - bend.x) > 3.0f) bend.x = sign(bend.x - h.p.x) * 3.0f + h.p.x;
    bend.z = (bend.z >= 0.0f ? 1.0f : -1.0f) * side;
  }
  if (!(level_squared(h.p, bend) > 0.09f) || !(level_squared(target, bend) > 0.09f)) return {};
  return bend;
}
}  // namespace

bool can_walk_to_place(const WalkSight& s) { return s.team->part == 1; }
std::optional<Vec3> corner_back_first(const WalkSight& s, int man, const Vec3& target) { return back_before_aside(Here(s, man), target); }
std::optional<Vec3> corner_on_way_back(const WalkSight& s, int man, const Vec3& target) { return back_with_task(Here(s, man), target); }

Vec3 place_to_go(const WalkSight& s, int man, bool joins) {
  const Here h(s, man);
  if (told_where(h.he)) return h.he.told;
  if (s.line_waits && h.up * h.own().back + 6.0f > h.up * h.p.x) return h.p;
  Vec3 target = h.shape.places[at(man)];
  if (s.tuning.drops_with_line && !joins) drop_line(h, target), drop_with_line(h, target);
  if (!h.t.has_ball && h.defends.row == 1) {   // the midfield stays before the defence; 0x140950FD0
    const float deep = h.shape.rows[0][1].back - h.shape.rows[0][0].back, line = h.own().offside;
    if (deep > h.up * target.x - h.up * line) target.x = h.up * deep + line;
  }
  if (h.t.has_ball) stay_by_opponent(h, target);
  wait_for_first_pass(h, target);
  return inside_pitch(target, h.p, h.t.pitch, 0.0f);
}

void lay_way(const WalkSight& s, int man, bool joins, WalkOrder& order) {
  const Here h(s, man);
  const Vec3& target = order.target;
  order.corners = 0, order.along_line = false;
  const auto by = [&](const Via& bend, bool to_end) {
    order.corner[0] = h.p, order.corner[1] = *bend, order.corner[2] = target, order.corners = to_end ? 3 : 2;
  };
  // shortcut: the ways of work 32 and 10, of a pass and go, around other men and back from a corner are missing; when the team's ideas and the restarts are there.
  if (h.he.to_ball_side && h.up * target.x < h.up * h.p.x) return by(Vec3{target.x, 0.0f, h.t.ball.z}, true);   // 0x140958540
  if (!(level_squared(h.p, target) > 0.0001f)) {   // he is there; with the attack he has a way of no length all the same
    if (joins && h.p.x != target.x && h.p.z != target.z) order.corners = 2, order.corner[0] = h.p, order.corner[1] = target;
    return;
  }
  if (h.t.part == 1) {
    if (const Via line = along_offside_line(h, target, joins)) {
      order.along_line = true;
      return by(line, level_squared(target, h.p) > 1.0f);
    }
    if (const Via back = back_before_aside(h, target)) return by(back, true);
    if (h.t.men[at(man)].task_frames != 0)
      if (const Via back = back_with_task(h, target)) return by(back, true);
  }
  order.corners = 2, order.corner[0] = h.p, order.corner[1] = target;
}

namespace {
constexpr int32_t kRuns = 2, kWatches = 3;       // kinds of action

// He has run forward for a ball that did not come, and is before the line again. 0x14095C7B0
bool drops_off(const Here& h, const Vec3& target, bool joins) {
  const auto is_run = [](int32_t task) { return (task >= 29 && task <= 33) || (task >= 36 && task <= 39) || task == 44; };
  if (!joins || h.he.at_once || !is_run(h.he.last_run) || static_cast<uint32_t>(h.t.men[at(h.man)].task_frames) > static_cast<uint32_t>(h.s.frames(2.2f))) return false;
  if (!beyond_line(h.s, h.man, -8.0f) || beyond_line(h.s, h.man, 1.2f) || angle(direction(h.p, target), h.s.up_way()) < 95.0f) return false;
  return angle(h.s.up_way(), h.s.on_pitch(h.me).facing) <= 100.0f;
}

// Does a man who goes with the attack keep his eyes on the ball?
bool watches_in_attack(const Here& h, const Vec3& target, int32_t pace, const Vec3& ball, bool runs) {
  const float eases = runs ? 5.0f : 0.0f, closer = runs ? 1.0f : 0.0f, way = direction(h.p, target);
  bool watches = pace > 3 || eases + 45.0f <= angle(direction(h.p, h.he.looks_at), way);
  if (pace >= 3 && eases + 24.0f > angle(way, h.s.up_way())) {
    if (!(level_squared(h.p, ball) <= square(27.0f - closer)) && !(std::fabs(h.p.z - ball.z) <= 25.0f - closer)) watches = false;
    else if (std::fabs(h.p.x - target.x) > 16.0f - closer && !h.ahead(ball.x, h.p.x, closer + 10.0f)) watches = false;
  }
  return watches;
}

// And one who holds the shape? 0x140960750
bool watches_in_shape(const Here& h, const Vec3& target, int32_t pace) {
  const WalkSight& s = h.s;
  const ShapeSight& t = h.t;
  const float way = direction(h.p, target), from_ball = s.kept->metres(h.me), squared = level_squared(h.p, target);
  bool watches = false;
  if (from_ball < 40.0f && (pace < 3 || h.ahead(h.own().back, t.ball.x, 5.0f))) {
    const float ball_goes = math::direction_degrees(t.ball_velocity);
    watches = angle(ball_goes, s.kept->from_ball[at(h.me)]) < 60.0f || in_lane(h.p, t.real_ball, ball_goes, ramp_down(from_ball, 20.0f, 30.0f) * 2.0f + 4.0f, 100.0f);
  }
  const float looks = direction(h.p, h.he.looks_at);
  if (from_ball < 30.0f) {
    if (square(angle(way, s.up_way()) < 45.0f ? 3.0f : 5.0f) > squared) {
      watches = true;
    } else {
      if (t.holder >= kPlayersOnPitch && t.nearest_to_ball < kPlayersOnPitch && s.nearest_goes_to_it) watches = true;
      if ((h.defends.row != 0 || pace < 2 || h.ahead(h.p.x, target.x, 0.0f)) && angle(looks, way) > 45.0f) watches = true;
    }
  }
  const int32_t now = s.walker(h.me).action;
  if (pace > 2) {
    if (watches && angle(way, 0.0f) > 40.0f && angle(way, 180.0f) > 40.0f && !(squared <= square(12.0f - (now == kRuns ? 1.0f : 0.0f)))) watches = false;
  } else if (watches) {
    watches = (now == kRuns ? 5.0f : 0.0f) + 45.0f <= angle(looks, way);
  } else if (square(13.0f - (now == kRuns ? 1.0f : 0.0f)) > squared) {
    watches = angle(looks, way) > 75.0f - (now == kWatches ? 5.0f : 0.0f);
  }
  return watches;
}

// A defender far up the pitch who is to go even farther takes his time and looks where he goes. 0x1409520A0
bool strolls_forward(const Here& h, const Vec3& target, int32_t pace) {
  return pace < 4 && h.t.defends_as(h.man) <= Role::full_back && !h.t.needs_goals && !h.he.offers_himself && h.p.x * h.up >= 0.0f && h.ahead(target.x, h.p.x, 6.0f);
}

// A goalkeeper has the ball in his hands, and this man turns away from him to get forward. 0x14095B9F0
bool leaves_keeper(const Here& h, const Vec3& target) {
  const WalkSight& s = h.s;
  const ShapeSight& t = h.t;
  if (!t.in_hands || t.holder >= kPlayersOnPitch || s.throws_to == h.me || !h.ahead(h.p.x, target.x, 10.0f)) return false;
  const float facing = s.on_pitch(h.me).facing;
  if (angle(facing, s.pitch->bearing[at(t.holder)][at(h.me)]) > 22.0f && s.play_frames < s.frames(4.0f)) return true;
  std::vector<Keyed> men;
  for (int k = 0; k < kShapeMen; ++k) men.push_back({k, s.kept->squared[at(t.player(k))]});
  sort_by_key(men);
  if (men[0].man != h.man && s.kept->metres(t.player(men[1].man)) > s.kept->metres(h.me) + 12.0f) return false;
  for (const Keyed& m : men) {
    if (m.man == h.man || h.shape.roles[at(m.man)] >= Role::defensive_midfielder) continue;
    const float apart = level_squared(s.place(t.player(m.man)), t.real_ball);
    if ((apart < 324.0f && apart > 0.0f && angle(facing, direction(t.real_ball, s.place(t.player(m.man)))) < 35.0f) || m.key < 100.0f) return true;
  }
  return false;
}
}  // namespace

void choose_manner(const WalkSight& s, int man, bool joins, RunTimes& times, WalkOrder& order, const RunRules* rules) {
  const Here h(s, man);
  const ShapeSight& t = h.t;
  const Vec3& target = order.target;
  int32_t& pace = order.pace;
  int32_t& action = order.action;
  const bool runs = s.walker(h.me).action == kRuns;
  order.drops_off = false;
  // 190 degrees for both teams: a slip of the original. 0x1405C16C0
  if (s.holder_about_to_pass && s.kept->metres(h.me) < 20.0f && angle(190.0f, s.kept->from_ball[at(h.me)]) < 45.0f) {
    pace = std::min(h.he.way_pace, 3), action = kWatches;
    return;
  }
  if (h.he.to_ball_side && s.restart_frames < s.frames(2.7f)) {
    pace = 4, action = kRuns;
    return;
  }
  const float squared = level_squared(h.p, target), way = direction(h.p, target);
  Walker laid;
  Vec3 first_point;                          // without a way the middle of the pitch, as in the original
  if (order.corners != 0) {
    WayPlan plan;
    plan.corners = order.corners, plan.corner = order.corner;
    const WayPoints points = way_points(plan);
    first_point = points.point[points.count > 1], laid = on_new_way(points);
  }
  if (t.part == 1 && (t.line_given || s.gathers) && h.up * t.real_ball.x > h.up * h.p.x) {
    pace = squared >= 144.0f ? 4 : 3, action = kRuns;
  } else {
    if (drops_off(h, target, joins)) {
      PaceRules slow(s, man, target, times);
      slow.pace = 2, slow.mind_offside();
      pace = slow.pace, action = kWatches, order.drops_off = true;
      return;
    }
    pace = joins ? joining_pace(s, man, target, first_point, times, {rules, &laid}) : spared_pace(s, man, target, holding_pace(s, man, target, times));
    action = kRuns, order.sprints = joins && pace >= 4;
    if (joins && pace <= 3 && t.men[at(man)].has_style(0) && h.he.kind == kHoldsShape && !h.he.at_once && angle(s.up_way(), way) <= 90.0f)   // 0x140952A30
      pace = squared > 2.25f ? 4 : squared > 1.0f ? 3 : squared > 0.25f ? 2 : pace;
    bool watches = joins ? watches_in_attack(h, target, pace, t.in_hands ? t.real_ball : t.ball, runs) : watches_in_shape(h, target, pace);
    if (strolls_forward(h, target, pace)) pace = 3, watches = false;
    if (joins && watches && leaves_keeper(h, target)) watches = false;
    if (joins && h.he.curves && angle(way, s.up_way()) > 50.0f) {
      const Walker& now = s.walker(h.me);
      float left = 0.0f;                                                                                     // 0x140A760E0
      for (int32_t n = now.next; n < now.way.count; ++n) left = left + level(n == now.next ? h.p : now.way.point[at(n - 1)], now.way.point[at(n)]);
      if (left < 8.0f) watches = true, pace = std::min(pace, 3);
    }
    if (order.along_line) watches = false;
    if (s.holder_wishes[0] == 0 && watches && pace != 4) action = kWatches;
    // shortcut: work 10 has a pace and a look of its own; when the team's ideas are there.
    if (h.he.watches_less) action = kRuns;
  }
  if (pace >= 3 && action == kWatches && beyond_line(s, man, 0.3f)) action = kRuns;
  if (pace >= 3 && action == kWatches && joins && t.since_kick_off < static_cast<uint32_t>(s.frames(3.0f)) && h.ahead(t.ball.x, target.x, 7.0f)) action = kRuns;
  // Near the ball nobody of the team that has it turns his back on it.
  if (t.part != 1 || !t.has_ball || !(level_squared(t.ball, h.p) < 900.0f)) return;
  const float first = order.corners != 0 ? direction(h.p, first_point) : way;
  const int32_t at_ball = t.holder < kPlayersOnPitch ? t.holder : t.nearest_to_ball;
  if (angle(s.up_way(), first) > 45.0f && at_ball < kPlayersOnPitch && angle(first, direction(h.p, s.place(at_ball))) > 120.0f) pace = std::min(pace, 3), action = kWatches;
}

bool may_ease_off(const WalkSight& s, int man, const WalkOrder& order) {
  const Here h(s, man);
  if (may_run_past(s, man, order.target) || h.shape.supports[at(man)] != 0 || h.he.second_support != 0) return false;
  if (order.joins) return !order.sprints;
  if ((h.t.line_given || s.gathers) && h.up * h.t.real_ball.x > h.up * h.p.x) return false;
  return h.defends.row == 2 || level_squared(h.p, order.target) <= 3.2399998f;
}

bool turns_early(const WalkSight& s, int man, const WalkOrder& order) {
  if (may_run_past(s, man, order.target)) return false;
  if (order.joins) return !order.sprints;
  const Here h(s, man);
  return h.defends.row == 2 || level_squared(h.p, order.target) <= 5.76f;
}

WalkOrder walk_to_place(const WalkSight& s, int man, RunTimes& times, const RunRules* rules) {
  WalkOrder order;
  order.joins = told_where(s.men[at(man)]) ? s.men[at(man)].joined : joins_attack(s, man);
  order.target = place_to_go(s, man, order.joins);
  lay_way(s, man, order.joins, order);
  choose_manner(s, man, order.joins, times, order, rules);
  return order;
}

}  // namespace pes::match
