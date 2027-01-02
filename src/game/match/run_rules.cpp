#include "match/run_rules.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/ball_frame.h"
#include "match/body_height.h"
#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/player_move_rules.h"
#include "match/shape_helpers.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kGetsPass = 24, kCross = 8;     // a through pass as a kind of work; the long kick as a kind of action
// The kinds of actions that play the ball to somebody. 0x1405A7FE0
constexpr bool passes(int32_t action) { return action == 8 || action == 9 || action == 31 || action == 32 || action == 37 || action == 38 || action == 41 || action == 42; }
int32_t number(Role role) { return static_cast<int32_t>(role); }
float across(const Vec3& step) { return std::sqrt(step.z * step.z + step.x * step.x); }
float whole(const Vec3& step) { return std::sqrt((step.y * step.y + step.x * step.x) + step.z * step.z); }
bool plain_pass(int32_t touch) { return (touch >= 1 && touch <= 3) || touch == 16; }
// The players of a side who are on the pitch, the one with the lowest value first; after them nobody.
std::array<int32_t, kShapeMen> in_order(const WalkSight& w, int side, const std::array<float, 22>& by) {
  std::vector<Keyed> men;
  for (int32_t p = side * kShapeMen; p < (side + 1) * kShapeMen; ++p)
    if (w.on_pitch(p).takes_part) men.push_back({p, by[at(p)]});
  sort_by_key(men);
  std::array<int32_t, kShapeMen> out;
  out.fill(kNobodyInShape);
  for (size_t n = 0; n < men.size(); ++n) out[n] = men[n].man;
  return out;
}
}  // namespace

bool is_run(int32_t task, int32_t stage) { return is_run(task) || (task == Run::pulls_away && (stage == 6 || stage == 7)); }

RunRules::RunRules(const RunSight& sight)
    : s(sight), c(*sight.closer), m(c.marks()), w(c.around()), t(c.team()), before(w.shape()), up(t.up), line(offside_line_now(w)) {}

RunRules::Men RunRules::ordered(const std::array<float, 22>& by) const {
  Men out = in_order(w, t.side, by);
  for (int& n : out)
    if (n != kNone) n %= kShapeMen;
  return out;
}
std::array<int32_t, kShapeMen> RunRules::ordered_others(const std::array<float, 22>& by) const { return in_order(w, 1 - t.side, by); }
int RunRules::rank(const std::array<float, 22>& by, int man) const {
  const Men men = ordered(by);
  return static_cast<int>(std::ranges::find(men, man) - men.begin());
}
bool RunRules::guarded(int32_t player, float way, float width, float metres, bool keeper, float near) const {
  const Vec3& from = w.place(player);
  const int32_t first = player >= kShapeMen ? 0 : kShapeMen;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!keeper && before.plan_roles[i(n)] == Role::none) continue;   // whoever has the number of the own goalkeeper: a fault of the original. `player` is of this team then
    const Vec3& at = w.place(first + n);
    const float far = level_squared(from, at);
    if (far > near * near && far < metres * metres && std::fabs(turn(way, direction(from, at))) <= width * 0.5f) return true;
  }
  return false;
}
int32_t RunRules::own_at_ball() const {
  for (const int32_t p : {t.holder, t.receiver})
    if (is_player(p) && p / kShapeMen == t.side) return p;
  return is_player(t.nearest_to_ball) ? t.nearest_to_ball : kNone;
}
int32_t RunRules::follower(int man) const {
  for (int n = 0; n < kShapeMen; ++n)
    if (const int32_t q = (1 - t.side) * kShapeMen + n; w.on_pitch(q).takes_part && w.followed[i(n)] == mine(man)) return q;
  return kNobodyInShape;
}
bool RunRules::ball_at_feet() const {
  constexpr int32_t kTakenDown = 6, kHolds = 18;   // a kind of touch and one of actions (open)
  const int32_t by = own_at_ball();
  if (!is_player(by) || w.walker(by).action == kHolds || w.kept->squared[i(by)] > 42.25f || t.real_ball.y > 1.2f) return false;
  const Vec3& flies = c.path->velocity;
  const float kmh = across(flies) * 3.6f;
  if (std::fabs(turn(w.kept->from_ball[i(by)], math::direction_degrees(flies))) > 90.0f && kmh > 20.0f && kmh > kmh_from(across(w.expected(by)), t.rate)) return false;
  return w.touch_kind != kTakenDown || std::abs(m.frame - m.touch_frame) >= w.frames(0.2f) || (s.touch_56 != 4 && s.touch_56 != 5);
}
int32_t RunRules::way_lasts(int man) const {
  const ManOrders& his_orders = (*s.before)[i(man)];
  const ManOrders::Entry& last = his_orders.written[i(his_orders.newest)];
  return last.until - last.since;
}
bool RunRules::beside_ball(const Vec3& place) const { return sign(place.z) == sign(t.ball.z); }
bool RunRules::past_ball(int man, const Vec3& to) const { return sign(t.ball.z - his(man).z) != sign(to.z - his(man).z); }
bool RunRules::beyond_now(int man, float metres) const { return ahead_of(line, his(man).x, metres, up); }

bool RunRules::strong_in_air(int man) const {
  const AerialAbility &listed = t.men[i(man)].in_air_listed, &now = t.men[i(man)].in_air;
  const bool good = s.men[i(man)].good_header_listed;
  if (listed.height >= 195 || (listed.height >= 190 && (good || listed.heading > 80))) return true;
  if (listed.heading < 75 && !good) return false;
  constexpr float kWithoutRun = 0.054342967f;
  return jump_height(185.0f, 80, kWithoutRun) <= jump_height(now.height, now.jump, kWithoutRun) + (good ? 0.05f : 0.0f);
}
bool RunRules::is_target(int man) const {
  const ShapeMan& he = t.men[i(man)];
  return he.in_air_listed.height >= 190 || he.in_air_listed.heading > 85 || he.has_style(2) || he.has_style(3);
}
bool RunRules::heads_from_behind(int man) const {
  const ShapeMan& he = t.men[i(man)];
  return he.has_style(10) && he.in_air_listed.height >= 188 && (s.men[i(man)].awareness_listed >= 78 || he.in_air_listed.heading >= 78);
}
bool RunRules::heads_at_far_post(int man) const {
  if (task(man) == Run::to_cross && post(man) != CrossPost::behind) return false;
  const Vec3& p = his(man);
  if (std::fabs(p.z) > t.pitch.goal_area_half_width + 1.5f && beside_ball(p)) return false;
  if (t.pitch.penalty_area_half_width > std::fabs(t.ball.z)) return false;
  const AerialAbility& listed = t.men[i(man)].in_air_listed;
  return listed.height >= 190 && listed.heading >= 80 && t.pitch.penalty_area_x - 2.0f <= up * p.x;
}
bool RunRules::lone_forward(int man) const {
  if (role(man) != Role::centre_forward) return false;
  const int32_t men = before.rows[1][2].men;
  if (men == 1) return true;
  if (men != 3) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (n != man && on_pitch(n) && role(n) == Role::centre_forward) return false;
  return true;
}

bool RunRules::may_cross(int man) const {
  int32_t by = ball_man();
  if (!is_player(by)) by = t.nearest_to_ball;
  if (!is_player(by)) return false;
  const bool early = t.told(7), sent = !early && s.into_box_before[i(man)], any = early || sent;
  const PitchMeasures& pitch = t.pitch;
  const float x = ball_up(), wide = std::fabs(t.ball.z);
  if (!any && pitch.penalty_area_x > x && std::fabs(turn(w.moves_to(by), w.up_way())) > 65.0f) return false;
  if (!any || wide <= pitch.goal_area_half_width || ahead_of(w.their_line(), t.ball.x, -15.0f, up) || pitch.penalty_area_x - 10.0f <= x)
    if (pitch.penalty_area_x > x && pitch.penalty_area_half_width > wide) return false;
  if (any && between(8.0f, pitch.penalty_area_half_width, ramp_down(x, 10.0f, pitch.penalty_area_x * 0.6f) * 100.0f) > wide) return false;
  const bool guards = guarded(by, w.up_way(), 80.0f, 20.0f, true) || opponents_near(by, 3.5f);
  if ((guards ? 1.0f : 0.8f) < wing_share(pitch, t.ball, 6.0f)) return true;
  if ((sent ? pitch.penalty_area_x - 15.0f : early ? 0.0f : pitch.penalty_area_x - 5.0f) > x) return false;
  return pitch.goal_area_half_width + 3.0f <= wide || (pitch.goal_area_x <= x && pitch.goal.half_width <= wide);
}
bool RunRules::can_cross_now() const {
  int32_t by = t.holder;
  if (!is_player(by)) {
    by = t.receiver;
    if (!is_player(by) || by / kShapeMen != t.side) return false;
  }
  const Vec3& at = w.place(by);
  if (!may_cross(by % kShapeMen) && t.pitch.penalty_area_x - 6.0f > up * at.x) return false;
  if (t.pitch.penalty_area_half_width + 2.0f > std::fabs(at.z)) return false;
  const float way = w.up_way();
  if (guarded(by, way, 110.0f, 15.0f, true) || guarded(by, way, 165.0f, 5.5f, true) || guarded(by, way, 220.0f, 3.0f, true) || guarded(by, way, 265.0f, 2.2f, true)) return false;
  return is_player(t.holder) || level_squared(at, t.ball) < 25.0f || std::fabs(turn(way, direction(at, t.ball))) < 40.0f;
}
bool RunRules::has_open_wing(bool wide) const {
  const int32_t by = w.at_ball;
  if (!is_player(by) || t.pitch.penalty_area_half_width > std::fabs(t.ball.z)) return false;
  const float way = w.up_way(), more = wide ? 2.0f : 0.0f, farther = wide ? 0.8f : 0.0f;
  return std::fabs(turn(way, w.moves_to(by))) <= 85.0f && std::fabs(turn(way, w.on_pitch(by).facing)) <= 85.0f && !guarded(by, way, more + 90.0f, farther + 40.0f, true) &&
         !guarded(by, way, more + 160.0f, farther + 4.5f, true) && !guarded(by, way, more + 120.0f, farther + 6.0f, true);
}
bool RunRules::has_room() const {
  const int32_t by = w.at_ball;
  if (!is_player(by)) return false;
  if (t.part != 1 && t.restart_detail == 2) return true;
  return !opponents_near(by, 1.0f) && !guarded(by, w.up_way(), 120.0f, 4.5f, true) && std::fabs(turn(w.moves_to(by), w.up_way())) < 60.0f;
}
bool RunRules::quick_counter() const {
  if (t.part != 1) return false;
  const int32_t by = ball_man();
  if (!is_player(by) || (!is_player(t.holder) && w.kept->squared[i(by)] > 49.0f)) return false;
  if (by / kShapeMen != t.side || w.holder_wishes[2] <= 0) return false;
  if (static_cast<uint32_t>(w.play_frames) < static_cast<uint32_t>(w.frames(1.2f)) || t.real_ball.y > 1.0f) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (task(n) == Run::chance) return false;
  const int man = by % kShapeMen;
  return std::fabs(turn(w.up_way(), w.on_pitch(by).facing)) <= 130.0f && !beyond(man, -12.0f) && !ahead_of(t.own_lines().front, his(man).x, -12.0f, up) && up * his(man).x <= t.pitch.penalty_area_x - 10.0f;
}
int RunRules::wanted_in_box() const {
  if (t.needs_goals) return 4;
  if (t.attack_level <= 1 || t.told(6)) return 2;
  const PitchMeasures& pitch = t.pitch;
  const float x = ball_up();
  if (t.told(7) && t.attack_level > 2 && x > 16.0f) return 3;
  const int32_t by = ball_man();
  if (!is_player(by) || (!is_player(t.holder) && w.kept->squared[i(by)] > 49.0f)) return 2;
  if (t.ball.y > 1.5f || pitch.penalty_area_x > x) return 2;
  const float facing = w.on_pitch(by).facing;
  if (angle(facing, w.up_way()) > 90.0f) return 2;
  if (pitch.penalty_mark_x > x && std::fabs(turn(facing, t.ball.z <= 0.0f ? 180.0f : 0.0f)) < 68.0f) return 2;
  if (!opponents_near(by, 7.5f) || std::fabs(t.ball.z) > pitch.penalty_area_half_width) return 3;
  constexpr int32_t kTableDribble = 72;
  return w.walker(by).action == kTableDribble || opponents_near(by, 1.5f) || guarded(by, w.up_way(), 240.0f, 6.5f, true) ? 2 : 3;
}

bool RunRules::runs(int man) const {
  const int32_t work = w.walker(mine(man)).work;
  return work != 4 && work != 5 && work != 89 && is_run(task(man), s.men[i(man)].stage);
}
bool RunRules::lies(int man) const {
  const int32_t action = w.walker(mine(man)).action;
  return action == 87 || action == 17 || (action >= 80 && action <= 83) || action == 15;
}
bool RunRules::short_pass_to(int man) const {
  constexpr int32_t kShort = 0;
  const auto plays = [](int32_t action) { return action == 9 || action == 31 || action == 37 || action == 41; };
  const int32_t by = ball_man(), me = mine(man);
  if (!is_player(by)) return false;
  const RunMan& gives = plans_of(by);
  if (gives.kicks_how != kShort) return false;
  if (gives.kicks_for == me || (plays(gives.next_action) && m.players[i(by)].kicks_to == me)) return true;
  if (!plays(w.walker(by).action)) return false;
  bool his_way = false;                      // the pass goes to him and to nobody else
  for (const int n : ordered(w.kept->squared)) {
    if (n == kNone || mine(n) == by) continue;
    const int32_t q = mine(n);
    if (!(std::fabs(turn(wrapped_degrees(w.pitch->bearing[i(by)][i(q)]), c.players[i(by)].sends_to)) < 25.0f) || !(w.pitch->distance_squared(by, q) < 400.0f)) continue;
    if (q != me) return false;
    his_way = true;
  }
  return his_way;
}
int32_t RunRules::runs_there(int32_t player, const Vec3& to) const {
  const int32_t action = w.walker(player).action;
  const float far = level_squared(w.place(player), t.ball);
  int32_t start = w.frames(far < 196.0f ? 0.28f : far < 676.0f ? 0.35f : 0.38f);
  if (action == 8 || action == 9 || action == 31 || action == 32 || action == 37 || action == 38 || action == 41 || action == 42) start = std::max(m.players[i(player)].touch - m.players[i(player)].played, 0);
  const Vec3 goes = w.expected(player);
  return frames_to(player, to, along_way(w.walker(player), w.place(player), start, std::sqrt((goes.y * goes.y + goes.x * goes.x) + goes.z * goes.z), t.rate));
}
// The men beside the ball and little before the last but one line of the others; a bit for each. 0x140A4F230
uint32_t RunRules::beside_ball_line(bool first_has_ball) const {
  const Vec3& ball = t.ball;
  const int side = first_has_ball ? 0 : 1;           // whichever team it is: for the team without the ball the original counts the men of the other one
  const float to = side == t.side ? up : -up;
  const auto& along = w.kept->goal(to).along;
  float last = 0.0f;
  std::array<int32_t, kShapeMen> against = ordered_others(along);
  if (side != t.side) {
    const Men own = ordered(along);
    std::ranges::transform(own, against.begin(), [&](int n) { return n == kNone ? kNone : mine(n); });
  }
  for (const int32_t q : against)
    if (is_player(q) && to * w.place(q).x <= (ball.x - to * 1.5f) * to) {
      last = w.place(q).x;
      break;
    }
  if (to * last <= (ball.x - to * 7.0f) * to) last = ball.x - to * 7.0f;
  uint32_t men = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = side * kShapeMen + n;
    const Vec3& p = w.place(q);
    if (!w.on_pitch(q).takes_part || q == ball_man()) continue;
    if ((p.x * to > (ball.x - to * 5.0f) * to || p.x * to > last * to) && p.x * to > (ball.x - to * 12.0f) * to && std::fabs(p.z - ball.z) <= 52.0f) men |= 1U << n;
  }
  return men;
}

bool RunRules::alone_ahead(int man) const {
  if (guarded(mine(man), w.up_way(), 100.0f, 20.0f, false)) return false;
  for (const Neighbour& he : w.pitch->near[i(mine(man))][i(1 - t.side)]) {
    if (!is_player(he.player)) continue;
    const Vec3& at = w.place(he.player);
    if ((he.player != w.their_keeper || up * at.x <= up * w.their_line()) && std::fabs(at.z - his(man).z) <= 6.5f && ahead_of(his(man).x, at.x, -3.8f, up)) return false;
  }
  return true;
}
int32_t RunRules::frames_to_play(int man, int32_t by) const {
  const float rate = t.rate, far = level_squared(his(man), t.ball);
  int32_t frames = w.frames(far < 196.0f ? 0.28f : far < 676.0f ? 0.4f : 0.6f) + w.frames(0.1f);
  if (!is_player(by)) return frames;
  const int32_t action = w.walker(by).action;
  const MarkPlayer& does = m.players[i(by)];
  if (kicks_in_play(action) || restarts(action)) return std::max(does.touch - does.played, 0);
  if (action == 7) return frames + std::max(does.touch - does.played, 0);
  if (action == 4) {                         // he dribbles
    const PitchPlayer& he = w.on_pitch(by);
    if (std::fabs(turn(he.facing, direction(he.position, c.looks_at[i(by)]))) > 140.0f) return 2 * frames;
    const float squared = w.kept->squared[i(by)];
    if (squared > 4.0f) {
      const Vec3& flies = c.path->velocity;
      const float later = (std::sqrt(squared) - 2.0f) / (w.metres_at(12.9f) - across(flies) * 0.8f / rate);
      if (later > 0.0f) frames += static_cast<int32_t>(later);
    }
  } else if (t.holder == by) {
    if (action == 40 && !s.ball_man_goes_on) frames += std::max(s.ball_man_free_at - does.played, 0);
  } else if (w.walker(by).work == 5 || w.walker(by).work == 7) {
    const auto most = static_cast<float>(w.frames(10.0f));
    const float comes = w.at_ball_frames > most ? most : std::max(0.0f, w.at_ball_frames);
    if (action == 40) frames += std::max(does.touch - does.played, 0);
    frames = std::max(frames, static_cast<int32_t>(comes + static_cast<float>(w.frames(0.1f))));
  } else {
    frames += w.frames(0.3f);
  }
  if (m.touched_by != by) return frames;
  const float kmh = across(c.path->velocity) * 3.6f;       // the ball has just left his foot
  if (!(kmh > 18.0f)) return frames;
  const float quicker = kmh - rate * 60.0f * 60.0f / 1000.0f * across(w.expected(by));
  const auto settles = static_cast<int32_t>(static_cast<float>(w.frames(0.2f)) * ramp_up(quicker, 4.0f, 15.0f) + static_cast<float>(w.frames(0.1f)));
  return frames + std::max(settles - std::abs(m.frame - m.touch_frame), 0);
}
Vec3 RunRules::run_end(int man) const {
  const int32_t run = task(man);
  const Vec3& p = his(man);
  const Walker& he = w.walker(mine(man));
  if (!runs(man) && run != Run::to_cross) return he.way_end;
  const float at = line_at_pass(man);
  if (run == Task::pass_and_go || run == Task::pass_and_go + 1) return {at, 0.0f, p.z};
  if (run >= Run::second_line && run <= Run::counter) {
    if (s.men[i(man)].stage == 2) {
      Vec3 out = p;
      go(out, wrapped_degrees(w.up_way()), 7.0f);
      return out;
    }
    if (s.men[i(man)].stage == 4) return {he.way_end.x, he.way_end.y, p.z - (he.way_end.z - p.z)};
  }
  if (he.way.count == 0) return he.way_end;
  const Vec3 right{at, 0.0f, 100.0f}, left{at, 0.0f, -100.0f};
  const auto points = std::span(he.way.point).first(i(he.way.count));
  const auto past = std::ranges::find_if(points, [&](const Vec3& v) { return up * v.x > up * at; });
  if (past != points.end() && past != points.begin()) return ways_cross(*past, *(past - 1), right, left).value_or(he.way_end);
  return ways_cross(p, points.front(), right, left).value_or(Vec3{at, 0.0f, he.way_end.z});
}
bool RunRules::through_for(int man, bool ordered) const {
  const int32_t by = w.at_ball, he = mine(man);
  if (!is_player(by) || by == he) return false;
  const RunMan& gives = plans_of(by);
  const MarkPlayer& means = m.players[i(by)];
  if (gives.last_order == kGetsPass && w.kept->squared[i(by)] < 4.0f && !beyond(man, 2.0f)) return true;
  if (!c.players[i(by)].steered) {
    if (gives.would_kick == kGetsPass && gives.would_kick_to == he) return true;
  } else if (gives.dribbles_how == 2 || gives.dribbles_how == 3) {
    if (std::fabs(turn(gives.next_way, w.kept->from_ball[i(he)])) < 50.0f) return true;
  }
  if (gives.kicks_how != 2 && gives.kicks_how != 3 && means.next_kick != kGetsPass) return false;
  if (gives.kicks_how == 3) {
    if (gives.kicks_for == he) return true;
    if (is_player(gives.kicks_for)) return false;
  }
  if (ordered && passes(gives.next_action) && means.kicks_to == he) return true;
  if (!passes(w.walker(by).action)) return false;
  const float far = level_squared(w.place(by), w.place(he));
  return std::fabs(turn(w.pitch->bearing[i(by)][i(he)], c.players[i(by)].sends_to)) < 60.0f && far < 2025.0f;
}
bool RunRules::cross_for(int man) const {
  const int32_t by = w.at_ball, he = mine(man);
  if (!is_player(by)) return false;
  const RunMan& gives = plans_of(by);
  if (gives.kicks_how != 2) return false;
  if (gives.next_action == kCross && m.players[i(by)].kicks_to == he) return true;
  if (w.walker(by).action != kCross) return false;
  const float far = level_squared(w.place(by), w.place(he));
  return std::fabs(turn(w.pitch->bearing[i(by)][i(he)], c.players[i(by)].sends_to)) < 45.0f && far > 64.0f && far < 2025.0f;
}

bool RunRules::forward_waits(int man) const {
  const int32_t by = w.at_ball;
  const PitchMeasures& pitch = t.pitch;
  if (!lone_forward(man) || pitch.penalty_area_x - 12.0f > up * his(man).x || !is_player(by) || pitch.penalty_area_half_width + 4.0f > std::fabs(t.ball.z)) return false;
  int others = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    if (mine(n) == by || n == man || !on_pitch(n)) continue;
    if (up * his(n).x > pitch.penalty_area_x && pitch.goal_area_half_width > std::fabs(his(n).z)) {
      ++others;
      break;                                 // one before the goal, and nobody is counted any more
    }
    others += task(n) == Run::to_cross;
  }
  if (others > 1) return false;
  const auto& near = w.pitch->near[i(by)][i(t.side)];
  const auto is_he = [&](const Neighbour& who) { return who.player == mine(man); };
  if (std::ranges::find_if(near, is_he) - near.begin() > 1) return true;
  if (!guarded(by, w.up_way(), 120.0f, 7.0f, true) || !guarded(by, w.up_way(), 80.0f, 15.0f, true)) return true;
  const auto mate = std::ranges::find_if(near, [&](const Neighbour& who) { return is_player(who.player) && who.player != by && !is_he(who); });
  return mate != near.end() && mate->distance_squared <= 169.0f;
}
bool RunRules::runs_free(int man) const {
  if (task(man) != Run::to_cross && !is_run(task(man))) return false;
  const Vec3 &p = his(man), &end = w.walker(mine(man)).way_end;
  const float way = direction(p, end), to = w.up_way();
  return std::fabs(p.z) <= t.pitch.goal_area_half_width - 2.0f && std::fabs(turn(to, way)) <= 75.0f && up * p.x <= t.pitch.penalty_mark_x + 1.0f && std::fabs(p.z - t.ball.z) >= 3.0f &&
         !ahead_of(t.ball.x, p.x, 1.0f, up) && !guarded(mine(man), to, 80.0f, 100.0f, false) && !guarded(mine(man), way, 80.0f, 100.0f, false) && !guarded(mine(man), to, 175.0f, 3.7f, false);
}
bool RunRules::waits_for_cutback(int man) const {
  const int32_t by = own_at_ball();
  const PitchMeasures& pitch = t.pitch;
  const float wide = std::fabs(t.ball.z), way = w.up_way();
  if (!is_player(by) || pitch.penalty_mark_x > ball_up() || pitch.goal_area_half_width > wide || wide > pitch.penalty_area_half_width) return false;
  return std::fabs(turn(way, w.on_pitch(by).facing)) <= 65.0f && std::fabs(turn(way, w.moves_to(by))) <= 65.0f && !guarded(by, way, 90.0f, 8.0f, true) && std::fabs(his(man).z - t.ball.z) >= 7.0f &&
         std::fabs(his(man).z) <= pitch.goal_area_half_width;
}
bool RunRules::near_who_turned(int man) const {
  if (!is_player(t.holder) || static_cast<uint32_t>(w.run_frames) < static_cast<uint32_t>(w.frames(0.8f))) return false;
  const Vec3 &from = w.place(t.holder), &p = his(man);
  const PitchMeasures& pitch = t.pitch;
  const float way = w.up_way(), x = up * p.x;
  if (std::fabs(turn(way, w.moves_to(t.holder))) < 90.0f || std::fabs(from.z) > pitch.penalty_area_half_width || pitch.penalty_area_x > x || x > pitch.penalty_mark_x) return false;
  if (up * from.x > x && std::fabs(p.x - from.x) > 8.0f) return false;
  const float aside = std::fabs(p.z - from.z);
  return !(level_squared(p, from) >= 225.0f && aside >= 14.0f && (std::fabs(turn(way, direction(from, p))) <= 85.0f || aside >= 25.0f));
}
bool RunRules::sees_way_past(int man) const {
  const int32_t marker = follower(man);
  if (!is_player(ball_man()) || !is_player(marker)) return false;
  const PitchMeasures& pitch = t.pitch;
  const Vec3 &p = his(man), &q = w.place(marker);
  const float edge = pitch.penalty_area_x, x = up * p.x, up_way = w.up_way();
  const auto off_up = [&](float way) { return std::fabs(turn(up_way, way)); };
  if (edge + 2.0f > ball_up() || (pitch.penalty_area_half_width > std::fabs(t.ball.z) && std::fabs(p.z - t.ball.z) < 10.0f) || off_up(direction(t.ball, p)) < 75.0f) return false;
  if (!in_fan(q, p, up_way, 90.0f, 7.0f, 0.0f) && !in_fan(q, p, up_way, 120.0f, 5.0f, 0.0f)) return false;
  if (pitch.goal_area_x - 5.0f > x) {
    const float to_him = turn(up_way, direction(p, q)), to_ball = turn(up_way, direction(p, t.ball));
    if (sign(to_him) == sign(to_ball) && std::fabs(to_him) > 30.0f) return false;
  }
  if (edge + 1.0f <= x && std::fabs(p.z) > pitch.goal.half_width && sign(p.z) == sign(t.ball.z))
    return std::fabs(q.z) <= std::fabs(p.z) && off_up(wrapped_degrees(w.pitch->bearing[i(mine(man))][i(marker)])) >= 35.0f;
  return true;
}
int32_t RunRules::third_of(const Vec3& place) const {
  if (t.pitch.half_width / 3.0f + 2.0f > std::fabs(place.z)) return 0;
  return sign(place.z) == up ? 2 : 1;
}
bool RunRules::comes_short(int man) const {
  const int32_t by = w.at_ball;
  const PitchMeasures& pitch = t.pitch;
  const float way = w.up_way(), wide = std::fabs(t.ball.z);
  if (!is_player(by) || s.men[i(man)].stage == 8 || ball_up() > pitch.penalty_mark_x + 2.0f) return false;
  const bool deep = ball_up() <= -28.0f, far_up = !deep && ball_up() >= 22.0f;
  if (plain_pass(w.touch_kind) && far_up && ahead_of(t.lines[i(1 - t.side)].back, t.ball.x, 0.0f, up) && level_squared(s.touch_place, t.ball) > 100.0f &&
      std::fabs(turn(way, direction(s.touch_place, t.ball))) < 65.0f)
    return false;
  const int place = rank(w.kept->squared, man);
  if (role(man) >= Role::centre_forward && place > 1 && wide > pitch.penalty_area_half_width + 4.0f) return false;
  if ((t.told(7) || s.into_box_before[i(man)]) && (place > 2 || role(man) >= Role::second_striker)) return false;
  if (can_cross_now() || forward_waits(man) || runs_free(man) || waits_for_cutback(man)) return false;
  const Vec3& p = his(man);
  const RunMan &gives = plans_of(by), &he = s.men[i(man)];
  const bool turned = (wide <= pitch.penalty_area_half_width || ball_up() <= pitch.penalty_mark_x - 2.0f) && std::fabs(turn(way, w.on_pitch(by).facing)) >= 130.0f && std::fabs(turn(way, w.moves_to(by))) >= 130.0f &&
                      whole(w.expected(by)) <= w.metres_at(10.32f) && level_squared(t.ball, p) <= 196.0f && gives.weak_foot < 3 && he.foot == (up * p.z <= 0.0f ? 1 : 0);
  return turned || near_who_turned(man);
}
bool RunRules::midfield_goes(int man) const {
  constexpr int32_t kMidfield = static_cast<int32_t>(ShapeRow::midfield);
  const float half = t.pitch.penalty_area_half_width;
  if (t.attack_level > 2 || before.seats[1][i(man)].row != kMidfield || stays_back(man) || t.told(8, mine(man)) || std::fabs(before.places[i(man)].z) > half) return false;
  if (role(man) >= Role::side_midfielder || rank(w.kept->goal(up).along, man) < 3) return false;
  for (int n = 0; n < kShapeMen; ++n) {
    if (n == man || !on_pitch(n) || before.seats[1][i(n)].row != kMidfield || stays_back(n) || t.told(8, mine(n))) continue;
    if (up * his(n).x > up * his(man).x || std::fabs(before.places[i(n)].z) > half) continue;
    if (task(n) != Run::to_cross && !is_run(task(n))) return false;
  }
  return true;
}
bool RunRules::may_leave(int man) const {
  const auto plan = [&](int n) { return number(t.defends_as(n)); };
  if (plan(man) > 2 || s.needs_goals || quick_counter() || (plan(man) == 2 && t.told(4))) return true;
  const bool he_runs = runs(man);
  const float far = level_squared(his(man), t.ball);
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && n != man && plan(n) <= 2 && plan(n) != 0 && runs(n) && (!he_runs || level_squared(his(n), t.ball) <= far)) return false;
  return true;
}
bool RunRules::may_go_in(int man, bool settled) const {
  const PitchMeasures& pitch = t.pitch;
  const Vec3& p = his(man);
  const int32_t he = mine(man);
  if (pitch.penalty_area_half_width > std::fabs(t.ball.z)) return false;
  if (settled && std::fabs(w.walker(he).way_end.z) < 8.5f) return false;
  if (task(man) == Run::chance && w.men[i(man)].at_once && w.men[i(man)].kind != 48) return false;
  if (std::fabs(p.z - t.ball.z) > 50.0f) return false;
  const bool sent = t.told(7) || s.into_box_before[i(man)];
  if (!sent && !has_room()) return false;
  if (!ahead_of(line, t.ball.x, sent ? -18.0f : -8.0f, up)) return false;
  const float x = ball_up();
  if (pitch.penalty_area_x - 14.0f > x || (std::fabs(p.z) > std::fabs(t.ball.z) && beside_ball(p))) return false;
  const bool can = can_cross_now();
  if ((!can && std::fabs(p.z - t.ball.z) < 12.0f) || comes_short(man)) return false;
  // How many go in already.
  const int32_t by = own_at_ball();
  int goes = 0;
  for (int n = 0; n < kShapeMen; ++n) {
    if (!on_pitch(n) || n == man || he == by) continue;      // the original asks about the man himself here, so the man at the ball counts as one of them
    const Vec3& at = his(n);
    if (task(n) != Run::to_cross) {
      if (!is_run(task(n)) && (!beyond(n, -5.0f) || up * at.x > pitch.penalty_area_x)) continue;
      if (std::fabs(at.z) > pitch.goal_area_half_width + 2.0f) continue;
    }
    goes += pitch.penalty_area_x - 10.0f <= at.x * up || ahead_of(t.ball.x, at.x, -14.0f, up);
  }
  if (role(man) != Role::centre_forward && goes >= 2 && std::fabs(p.z - t.ball.z) < 16.0f) {
    const auto& squared = w.kept->goal(up).squared;
    if (!can || rank(squared, man) > 1 || std::fabs(p.z) > pitch.goal_area_half_width + 4.0f) return false;
    for (const int n : ordered(squared)) {
      if (n == kNone || n == man) continue;
      if (squared[i(mine(n))] > 400.0f) break;
      if (task(n) == Run::to_cross) return false;
    }
  }
  if (goes != 0 && can && is_player(by) && pitch.penalty_area_x > x) {
    const Vec3 end = run_end(man);
    if (!guarded(he, direction(p, end), 60.0f, 15.0f, false) && !guarded(by, direction(t.ball, end), 70.0f, 5.0f, true) &&
        (static_cast<uint32_t>(way_lasts(man)) < static_cast<uint32_t>(w.frames(2.0f)) || across(w.expected(he)) > w.metres_at(22.5f) * 0.8f))
      return false;
  }
  if (is_player(by) && pitch.penalty_area_x - 6.0f > x && by == t.holder) {       // nobody of the others must be sooner behind the line than the man with the ball
    const Vec3 to{up * 5.0f + line, 0.0f, t.ball.z};
    const auto needs = static_cast<int32_t>(static_cast<float>(frames_to(by, to)) * 1.1f);
    const auto& along = w.kept->goal(up).along;
    std::vector<Keyed> others;
    for (int32_t q = kShapeMen * (1 - t.side); q < kShapeMen * (2 - t.side); ++q)
      if (w.on_pitch(q).takes_part) others.push_back({q, along[i(q)]});
    sort_by_key(others);
    for (const Keyed& other : others) {
      if (up * w.place(by).x > up * w.place(other.man).x) break;
      if (needs > frames_to(other.man, to)) return false;
    }
  }
  return true;
}

int32_t RunRules::frames_to(int32_t player, const Vec3& to, const Vec3& from) const {
  const Vec3 step = w.expected(player);
  const float metres = level(from, to), way = direction(from, to), moves = math::direction_degrees(step), speed = across(step);
  const float sprint = w.metres_at(12.9f), run = w.metres_at(22.5f), jog = w.metres_at(32.7f), walk = w.metres_at(72.0f);
  const float fast = ramp_up(kmh_from(speed, t.rate), 11.0f, 22.0f), least = (1.0f - fast) * 35.0f + 30.0f, off = std::fabs(turn(moves, way));
  const float turns = static_cast<float>(static_cast<uint32_t>(w.frames(1.0f)) * 2U) / 48.0f;      // degrees in a frame
  float now = (math::table_sine(off + 90.0f, speed)) * ramp_down(off, least, least + 25.0f), gone = 0;
  int32_t frames = 0;
  const auto reached = [&] {
    if (now > sprint * 0.8f && off < 55.0f) {
      const float takes = off / turns;
      if (takes * now >= metres) return frames = static_cast<int32_t>(metres / now), true;
      gone = takes * now, frames = static_cast<int32_t>(takes);
    }
    const struct { float from, to, seconds; } gears[]{{walk, jog, 0.15f}, {jog, run, 0.3f}, {run, sprint, 1.3f}};
    for (const auto& gear : gears) {
      if (!(gear.to > now)) continue;
      const float gain = gear.to - now;
      now = std::fmax(now, ((gear.to - gear.from) * 50.0f) / 100.0f + gear.from);
      const float takes = gain / ((gear.to - gear.from) / static_cast<float>(static_cast<uint32_t>(w.frames(gear.seconds))));
      if (now * takes + gone >= metres) break;
      gone = now * takes + gone, now = gear.to, frames += static_cast<int32_t>(takes);
    }
    return false;
  };
  if (!reached()) frames += static_cast<int32_t>((metres - gone) / now);
  const auto turning = static_cast<int32_t>(static_cast<float>(static_cast<uint32_t>(w.frames(0.25f))) * ramp_up(std::fabs(turn(w.on_pitch(player).facing, way)), 90.0f, 155.0f));
  auto braking = static_cast<int32_t>(static_cast<float>(static_cast<uint32_t>(w.frames(0.4f))) * fast);
  if (w.walker(player).action == 3) braking = static_cast<int32_t>(static_cast<float>(braking) * 0.5f);
  return frames + static_cast<int32_t>(static_cast<float>(braking) * ramp_up(off, 65.0f, 120.0f) + static_cast<float>(turning));
}

}  // namespace pes::match
