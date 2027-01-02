#include "match/hold_before_line.h"

#include <algorithm>
#include <cmath>

#include "math/angle.h"
#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/holder_sight.h"
#include "match/player_move_rules.h"
#include "match/shape_helpers.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::table_sine, math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kPassTouch = 2, kShortPass = 9, kTableDribble = 72, kHoldsPlace = 48;   // kinds of a touch, of actions, and of work (open)

float across(const Vec3& step) { return std::sqrt(step.z * step.z + step.x * step.x); }
float whole(const Vec3& step) { return std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z); }

// How fast the original expects a man to change his speed, in metres a frame.
struct Speeds {
  explicit Speeds(const WalkSight& w) : sprint(w.metres_at(12.9f)), run(w.metres_at(22.5f)), jog(w.metres_at(32.7f)), walk(w.metres_at(72.0f)), slow(w.frames(0.3f)), quick(w.frames(0.15f)) {}
  float of(int32_t pace) const { return pace == 2 ? jog : pace == 3 ? run : pace == 4 ? sprint : walk; }
  float next(float now, float wanted) const {
    const float step = now >= run ? (sprint - run) / static_cast<float>(slow) : now >= jog ? (run - jog) / static_cast<float>(slow) : (jog - walk) / static_cast<float>(quick);
    if (step > std::fabs(wanted - now)) return wanted;
    return wanted <= now ? now - step : now + step;
  }
  float sprint, run, jog, walk;
  int32_t slow, quick;
};

// The last point of a way. Of no way at all the original takes numbers that lie before its points.
Vec3 last_point(const Walker& he) { return he.way.count != 0 ? he.way.point[at(he.way.count - 1)] : Vec3{he.way_end.y, he.way_end.z, he.way.point[0].x}; }

// One frame on a way. Whoever has less than a frame to the next point goes on to the one after it; the original compares the metres with their square there. 0x140597E90
void step_on(const Walker& he, float metres, Vec3& place, int32_t& next) {
  constexpr float kThere = 0.0009f;
  if (he.way.count <= next) return;
  const Vec3& point = he.way.point[at(next)];
  const float far = level_squared(place, point);
  const bool reached = far < kThere || metres > far;
  go_on(place, direction(place, point), metres);
  next += reached || level_squared(place, point) < kThere;
}

struct Holding {
  const RunRules& r;
  const WalkSight& w;
  const ShapeSight& t;
  const int man;
  const int32_t me;
  const Vec3& own;
  const float up, up_way;

  Holding(const RunRules& rules, int n) : r(rules), w(rules.w), t(rules.t), man(n), me(rules.mine(n)), own(rules.his(n)), up(rules.up), up_way(rules.w.up_way()) {}

  float off_up(float way) const { return std::fabs(turn(up_way, way)); }
  const auto& others_near() const { return w.pitch->near[at(me)][at(1 - t.side)]; }

  bool alone_ahead() const;
  float room_ahead() const;
  bool breaks_past() const;
  bool is_found() const;
  bool should_slow(const Walker& way, int32_t pace) const;
  bool somebody_goes_along(const Walker& way, int32_t pace) const;
};

// Nobody is near before him who could play him offside or catch him. 0x1405A5400
bool Holding::alone_ahead() const {
  if (r.guarded(me, up_way, 100.0f, 20.0f, false)) return false;
  for (const Neighbour& he : others_near()) {
    if (!RunRules::is_player(he.player)) continue;
    const Vec3& his = w.place(he.player);
    if ((he.player != w.their_keeper || up * his.x <= up * w.their_line()) && std::fabs(his.z - own.z) <= 6.5f && ahead_of(own.x, his.x, -3.8f, up)) return false;
  }
  return true;
}
// 0 to 1: how far to the side whoever is level with him stands. 0x140597BD0
float Holding::room_ahead() const {
  if (r.guarded(me, up_way, 100.0f, 20.0f, false)) return 0.0f;
  float room = 1.0f;
  for (const Neighbour& he : others_near()) {
    if (!RunRules::is_player(he.player)) continue;
    const Vec3& his = w.place(he.player);
    const float aside = std::fabs(his.z - own.z);
    if (aside <= 10.0f && ahead_of(own.x, his.x, -0.5f, up)) room = std::min(ramp_up(aside, 5.5f, 9.0f), room);
  }
  return room;
}

// The man with the ball sees him, and the one who follows him runs along before him. 0x1405A4140
bool Holding::breaks_past() const {
  const int32_t by = t.holder;
  if (t.part != 1 || !RunRules::is_player(by) || w.walker(by).action == kTableDribble || r.beyond(man, 0.2f)) return false;
  const float facing = w.on_pitch(by).facing;
  if (std::fabs(turn(facing, w.pitch->bearing[at(by)][at(me)])) > 65.0f) return false;
  const int32_t he = r.follower(man);
  if (!RunRules::is_player(he)) return false;
  const Vec3& his = w.place(he);
  if (std::fabs(own.z - his.z) > 10.0f || off_up(facing) > 135.0f || off_up(w.moves_to(he)) > 80.0f) return false;
  if (w.metres_at(22.5f) > across(w.expected(he)) && w.walker(he).pace != 4) return false;
  return (in_fan(his, own, up_way, 120.0f, 10.0f, 0.0f) || in_fan(his, own, up_way, 180.0f, 7.0f, 0.0f)) && !r.beyond(man, 0.0f);
}
// He is on the run, and the man with the ball can find him before him. 0x1405A4490
bool Holding::is_found() const {
  if (t.part != 1) return false;
  int32_t by = t.holder;
  if (!RunRules::is_player(by)) {
    by = t.receiver;
    if (!RunRules::is_player(by) || by / kShapeMen != t.side || w.kept->squared[at(by)] > 25.0f) return false;
  }
  const int32_t action = w.walker(by).action;
  if (one_of(action, {7, 16, 17, 18, 21, kTableDribble}) || r.beyond(man, -0.7f) || !r.ball_at_feet() || per_frame(20.0f, t.rate) > across(w.expected(me))) return false;
  Vec3 to = own;
  go_on(to, up_way, 12.0f);
  const Vec3& from = w.place(by);
  return std::fabs(turn(direction(from, to), w.on_pitch(by).facing)) <= 75.0f && level_squared(from, to) <= 1225.0f;
}

// None of the others before him runs back as fast as he goes forward: he would not be alone. The original takes the number of a pace for the seconds of a hundred metres here.
bool Holding::somebody_goes_along(const Walker& way, int32_t pace) const {
  const float mine = std::fabs(table_sine(direction(own, last_point(way)), 1.0f)) * w.metres_at(static_cast<float>(pace)), speed = whole(w.expected(me));
  const auto others = r.ordered_others(w.kept->goal(up).along);
  for (size_t n = 1; n < others.size() && RunRules::is_player(others[n]); ++n) {
    const Vec3& his = w.place(others[n]);
    const Walker& he = w.walker(others[n]);
    if (up * own.x > up * his.x) return false;
    if (he.pace <= 2 || he.pace < pace || speed >= per_frame(5.0f, t.rate) + across(w.expected(others[n]))) continue;
    const float to = direction(his, last_point(he));
    if (off_up(to) <= 88.0f && mine <= per_frame(4.0f, t.rate) + std::fabs(table_sine(to, 1.0f)) * w.metres_at(static_cast<float>(he.pace))) return true;
  }
  return false;
}

// 0x1405A0080
bool Holding::should_slow(const Walker& way, int32_t pace) const {
  if (r.task(man) == Run::chance && !t.men[at(man)].sent_to_support && w.men[at(man)].kind != kHoldsPlace) return false;
  const int32_t by = w.at_ball;
  if (!RunRules::is_player(by) || (w.touch_kind == kPassTouch && r.m.kick_for == me)) return false;
  if (std::fabs(turn(direction(own, next_on_way(way)), up_way)) >= 88.0f || !runs_offside(r, man, way, pace, -1.0f)) return false;
  const auto runs_forward = [&](int32_t p) { return whole(w.expected(p)) > w.metres_at(12.9f) * 0.8f && off_up(w.moves_to(p)) < 55.0f; };
  if (const int32_t last = last_two(w, 1 - t.side).first; RunRules::is_player(last) && !(pace > 3 && r.beyond_now(man, -2.2f)) && runs_forward(last) && ahead_of(own.x, w.place(last).x, 1.0f, up)) return false;
  const int with_ball = by % kShapeMen;
  if (r.beyond_now(with_ball, -6.0f) && !r.beyond_now(man, -2.0f) && up * w.place(by).x > up * own.x && runs_forward(by)) return false;
  if (!r.through_for(man, false)) return !somebody_goes_along(way, pace);
  return r.beyond_now(man, 0.0f) || w.walker(by).action != kShortPass || r.frames_to_play(man, by) > w.frames(0.15f) || whole(w.expected(me)) > w.metres_at(22.5f) * 0.8f;
}
}  // namespace

Walker on_new_way(const WayPoints& way) {
  Walker he;
  he.way = way, he.next = 1;
  if (way.count != 0) he.way_end = way.point[at(way.count - 1)];
  return he;
}

bool runs_offside(const RunRules& r, int man, const Walker& way, int32_t pace, float metres) {
  const Holding he(r, man);
  const WalkSight& w = r.w;
  const int32_t by = w.at_ball;
  int32_t frames = r.frames_to_play(man, by);
  if (RunRules::is_player(by) && r.t.part == 1 && !sends_ball(w.walker(by).action)) {
    const Vec3 end = r.run_end(man), &from = w.place(by);
    if (level_squared(from, end) > 64.0f)    // whoever has to turn for him needs longer
      frames = static_cast<int32_t>(static_cast<float>(w.frames(0.15f)) * ramp_up(std::fabs(turn(w.on_pitch(by).facing, direction(from, end))), 65.0f, 180.0f) + static_cast<float>(frames));
  }
  const Speeds speeds(w);
  const Vec3 step = w.expected(he.me);
  const float moves = math::direction_degrees(step), wanted = speeds.of(pace), line = r.line_at_pass(man);
  Vec3 place = he.own;
  if (frames != 0) {
    float speed = ramp_down(std::fabs(turn(moves, direction(he.own, last_point(way)))), 40.0f, 80.0f) * whole(step);
    const bool on_line = r.beyond(man, -1.2f) && he.off_up(moves) < 85.0f;
    const uint32_t most = std::min(static_cast<uint32_t>(frames), static_cast<uint32_t>(w.frames(10.0f)));
    int32_t next = way.next;
    for (uint32_t n = 1; n <= most; ++n) {
      speed = speeds.next(speed, wanted);
      if (on_line && n < static_cast<uint32_t>(w.frames(0.2f))) go_on(place, moves, speed);
      else step_on(way, speed, place, next);
    }
  }
  float before = std::min(he.alone_ahead() ? -0.5f : 0.0f, -he.room_ahead());
  if (metres >= 0.0f && std::fabs(metres) > std::fabs(before)) before = -metres;
  return ahead_of(line, place.x, before, r.up);
}

void hold_before_line(const RunRules& r, int man, const Walker& way, int32_t& pace) {
  const Holding he(r, man);
  if (pace <= 1 || (way.way.count != 0 && he.off_up(direction(he.own, way.way_end)) >= 90.0f) || he.breaks_past() || he.is_found()) return;
  if (!RunRules::is_player(r.t.holder) && !RunRules::is_player(r.t.receiver) && !RunRules::is_player(r.t.nearest_to_ball)) return;
  while (pace > 1 && he.should_slow(way, pace)) --pace;
}

void run_with_last_man(const RunRules& r, int man, const Walker& way, int32_t& pace) {
  if (pace >= 4) return;
  const Holding me(r, man);
  const WalkSight& w = r.w;
  const int32_t by = w.at_ball, last = last_two(w, 1 - r.t.side).first;
  if (!RunRules::is_player(by) || r.frames_to_play(man, by) < w.frames(0.1f) || !RunRules::is_player(last)) return;
  const Speeds speeds(w);
  const float moves = w.moves_to(me.me), line = r.line_at_pass(man), up = r.up;
  const auto runs = [&](int32_t p) { return speeds.run <= across(w.expected(p)) && w.walker(p).pace > 2; };
  int32_t he = last;
  if (!runs(last) || me.off_up(moves) > 45.0f) {        // his own direction in the place of the last man's, as in the original
    he = r.follower(man);
    if (!RunRules::is_player(he) || std::fabs(w.place(he).x - line) > 5.0f || !runs(he) || me.off_up(w.moves_to(he)) > 45.0f) return;
  }
  const Vec3& there = w.place(he);
  const float his_way = w.moves_to(he), allowed = std::min(me.alone_ahead() ? -1.0f : 0.0f, me.room_ahead() * -2.5f);
  const bool mine_straight = r.beyond(man, -1.2f) && me.off_up(moves) < 85.0f, his_straight = up * there.x > up * line - up * 1.2f && me.off_up(his_way) < 85.0f;
  for (int32_t tried = 4; tried > pace && tried > 2; --tried) {
    if (tried <= 3 && std::fabs(me.own.x - there.x) > 2.7f) return;
    Vec3 mine = me.own, his = there;
    float speed = whole(w.expected(me.me)), his_speed = across(w.expected(he));
    for (int32_t n = 1; n <= w.frames(2.0f); ++n) {
      speed = speeds.next(speed, tried == 4 ? speeds.sprint : speeds.run);
      if (mine_straight) go_on(mine, moves, speed);
      else mine = along_way(way, mine, 1, speed, r.t.rate);
      his_speed = speeds.next(his_speed, speeds.sprint);
      if (his_straight) go_on(his, his_way, his_speed);
      else his = along_way(w.walker(he), his, 1, his_speed, r.t.rate);
      if (ahead_of(line, mine.x, 5.0f, up)) break;
      if (up * his.x + allowed > up * mine.x) {
        pace = tried;
        return;
      }
      if (speed >= his_speed) break;
    }
  }
}

}  // namespace pes::match
