#include "match/first_defender.h"

#include <algorithm>
#include <cmath>

#include "match/action_groups.h"
#include "match/gait.h"
#include "match/match_board.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_down;
using math::turn;

namespace {
constexpr int32_t kGetsPass = 5, kCutsOff = 61;                             // kinds of work
constexpr int32_t kGoalKickTaken = 3, kPass = 1, kKicksHigh = 10;              // kinds of restart, of touch and of action
constexpr size_t i(int32_t n) { return static_cast<size_t>(n); }

struct Here {
  Here(const DefenderSight& sight, int n) : d(sight), s(*sight.marks), w(*s.around), t(*w.team), man(n), me(t.player(n)), up(t.up), p(w.place(me)), ball(t.ball),
                                            whom(is_player(t.holder) && t.holder / kShapeMen != t.side ? t.holder : is_player(t.other_nearest) ? t.other_nearest : kNobodyInShape) {}
  const DefenderSight& d;
  const MarkSight& s;
  const WalkSight& w;
  const ShapeSight& t;
  const int man;
  const int32_t me;
  const float up;
  const Vec3& p;
  const Vec3& ball;                          // where everybody expects it
  const int32_t whom;                        // 0x14062AC40: whom he goes at

  int32_t kind(int32_t player) const { return w.walker(player).action; }
  const MarkPlayer& he(int32_t player) const { return s.players[i(player)]; }
  bool plays(int32_t player) const {         // the ball, or is about to
    return runs_with_ball(kind(player)) || (kind(player) == 7 && !he(player).stops_ball) || (kicks_in_play(kind(player)) && !he(player).plays_on);
  }
  bool alone() const { return (*d.markers)[i(man)].alone != 0; }
  int32_t row() const { return w.shape().seats[0][i(man)].row; }
  bool early(int seconds) const { return t.since_kick_off < static_cast<uint32_t>(seconds * static_cast<int32_t>(t.rate)); }
  // One of the first so many of his team by their distance from the line that it attacks.
  bool among_foremost(int count) const {
    const auto& along = w.kept->goal(up).along;
    int before = 0;
    for (int32_t n = 0; n < kShapeMen; ++n)
      if (const int32_t other = t.player(n); other != me && (along[i(other)] < along[i(me)] || (along[i(other)] == along[i(me)] && other < me))) ++before;
    return before < count;
  }
};

// He is the nearest to the ball, or so near that it makes no difference.
bool is_nearer(const Here& h, float margin) {
  const float his = level(h.ball, h.w.place(h.whom)), own = level(h.ball, h.p);
  return his > own + margin || (own < 1.0f && his > own);
}

}  // namespace

bool has_open_way(const WalkSight& w, const Vec3& ball_in_tenth) {
  const ShapeSight& t = *w.team;
  const bool has_it = is_player(t.holder);
  const int32_t with_ball = has_it ? t.holder : t.other_nearest;
  if (!is_player(with_ball)) return false;
  const auto soon = [&](int32_t player) { return plus(w.place(player), static_cast<float>(w.frames(0.1f)), w.on_pitch(player).velocity); };
  const Vec3 then = soon(with_ball);
  if (!has_it && level_squared(then, ball_in_tenth) > 100.0f) return false;
  const bool all = t.attack_level >= 3;
  if (all && t.since_kick_off < static_cast<uint32_t>(5 * static_cast<int32_t>(t.rate))) return false;
  const float attack = w.home_way();
  if (std::fabs(turn(w.on_pitch(with_ball).facing, attack)) > 85.0f && (has_it || all)) return false;
  const float far = ramp(static_cast<float>(t.attack_level), 2.0f, 4.0f) * 4.0f + 6.0f;
  for (const Neighbour& he : w.pitch->near[i(with_ball)][i(t.side)]) {
    if (!is_player(he.player) || !t.men[i(he.player % kShapeMen)].on_pitch) continue;
    if (he.distance_squared > far * far) return true;
    const int32_t task = t.men[i(he.player % kShapeMen)].task;
    if (task != kGetsPass && task != 53 && task != Task::to_ball) continue;
    const float off = std::fabs(turn(direction(then, soon(he.player)), attack));
    if (off < 60.0f || (off < 90.0f && he.distance_squared < 4.0f)) return false;
  }
  return true;
}

bool leaves_it_to_another(const DefenderSight& d, int man) {
  const Here h(d, man);
  const ShapeSight& t = h.t;
  if (std::ranges::find(d.round_ball, h.me) != d.round_ball.end()) return false;
  const KeptDistances::Goal& own_goal = h.w.kept->goal(-h.up);
  const int32_t with_ball = is_player(t.holder) ? t.holder : d.gets_ball;
  if (is_player(with_ball) && with_ball / kShapeMen != t.side) {
    const PitchPlayer& he = h.w.on_pitch(with_ball);
    const int32_t action = h.kind(with_ball);
    const bool turns = (on_his_feet(action) || runs_with_ball(action)) && !gait_stands(he.gait);
    if (!turns && angle(he.facing, h.w.on_pitch(h.me).facing) < 65.0f && angle(he.facing, direction(he.position, h.p)) > 75.0f) {
      const float way = -t.pitch.penalty_area_x > h.up * he.position.x ? math::wrapped_degrees(own_goal.from[i(with_ball)] + 180.0f) : own_goal.ball_way;
      if (std::fabs(turn(way, direction(h.p, d.men[i(h.me)].meets_ball))) < 45.0f) return true;
    }
  }
  std::array<int32_t, kShapeMen> order{};
  for (int32_t n = 0; n < kShapeMen; ++n) order[i(n)] = t.player(n);
  const auto far = [&](int32_t player) { return t.men[i(player % kShapeMen)].on_pitch ? level_squared(h.w.place(player), h.ball) : KeptDistances::kNowhere; };
  std::ranges::stable_sort(order, {}, far);
  const float to_ball = direction(h.ball, t.real_ball), to_me = direction(h.ball, h.p);
  for (const int32_t other : order) {
    if (!t.men[i(other % kShapeMen)].on_pitch) break;
    const int32_t work = h.w.walker(other).work;
    if (other != h.me && work == kGetsPass && (!is_player(t.other_nearest) || d.men[i(other)].soon - d.men[i(t.other_nearest)].soon <= static_cast<int32_t>(t.rate * 0.3f))) return true;
    const float to_him = direction(h.ball, h.w.place(other));
    if (!(std::fabs(turn(to_him, to_me)) < 45.0f) || work != Task::presses) continue;
    if ((turn(to_ball, to_him) >= 0.0f) == (turn(to_ball, to_me) >= 0.0f) && level_squared(h.ball, h.p) > level_squared(h.ball, h.w.place(other))) return true;
  }
  return false;
}

int32_t press_or_delay(const DefenderSight& d, int man) {
  constexpr int32_t kPress = Task::presses, kDelay = Task::delays;
  const Here h(d, man);
  const ShapeSight& t = h.t;
  const WalkSight& w = h.w;
  const DefenderSight::Man& mine = d.men[i(h.me)];
  const float pen_x = t.pitch.penalty_area_x;
  if (t.line_given) return std::fabs(mine.meets_ball.z - h.p.z) < 5.0f ? kPress : static_cast<int32_t>(Task::base);
  if (d.touch_restart == kGoalKickTaken && w.touch_kind == kPass) return kPress;
  if (d.level / 100 < 1) return kDelay;
  if (const int32_t next = t.men[i(man)].next_task; next == kDelay || next == kPress) return next;

  bool another_presses = false;
  for (int32_t n = 0; n < kShapeMen; ++n) {
    const int32_t other = t.player(n);
    if (n == man || !t.men[i(n)].on_pitch) continue;
    if (h.plays(other) && h.s.touch_frame <= h.s.frame - h.he(other).played && h.he(other).played < h.he(other).touch) return kDelay;
    if (w.walker(other).work == kPress && level(h.ball, w.place(other)) < 25.0f) another_presses = true;
  }
  if (is_player(t.nearest_to_ball)) return kDelay;
  if (is_player(h.whom)) {
    const MarkPlayer& he = h.he(h.whom);
    const int32_t action = h.kind(h.whom);
    if ((at_the_ball(action) || action == 18) && level_squared(h.ball, h.p) < 9.0f && he.played > he.touch && he.busy_until != 0 && he.busy_until > w.frames(0.4f) + he.played) return kPress;
    if (action == 16 || action == 20 || lies_or_falls(action)) return kPress;
  }
  if (d.goes_in) return kPress;
  if (w.runs_free) return kDelay;
  if (t.line_mode && ((d.half == 1 && d.minute < 25) || (d.half == 3 && d.minute < 60)) && h.among_foremost(5)) return kPress;
  if (!is_player(h.whom)) return kDelay;
  const bool held = is_player(t.holder);
  if (held ? is_nearer(h, 1.0f) : w.touch_kind >= 9 && w.touch_kind <= 14 && is_nearer(h, 5.0f)) return kPress;
  if (w.set_on == h.whom) return kPress;
  if (another_presses) return kDelay;
  if (t.told(13) || (t.needs_goals && h.among_foremost(3))) return kPress;
  if (d.ball_lies > 2 * static_cast<int32_t>(t.rate) && level(h.ball, h.p) < 3.0f) return kPress;

  const int32_t work = w.walker(h.me).work;
  const float along = h.up * h.ball.x, own = h.up * h.p.x;
  if (work != kPress && along > -pen_x && along - 3.0f > own && d.outnumbered) return kDelay;
  const bool told = t.told(14, h.whom);
  if ((h.s.presses || told) && h.row() != 0 && !h.alone()) return kPress;
  if (((told && !held) || d.level / 100 == 6) && along > 15.0f - pen_x) return kPress;
  if (d.user_waits && !mine.waits && !told) return kDelay;
  if (t.attack_level >= 3 && ((along > own && h.early(5)) || (!held && h.row() != 0))) return kPress;
  if (work == kDelay && w.on_pitch(h.me).gait == 2) return kDelay;
  if (work == kPress && (mine.with_opponent || mine.work_frames < w.frames(0.5f))) return kPress;

  const float behind = h.up * t.own_lines().back + 5.0f;
  const bool deep = (behind > along && t.pitch.penalty_area_half_width > std::fabs(h.ball.z)) || (behind > own && t.pitch.penalty_area_half_width > std::fabs(h.p.z));
  if (held && (t.other_roles[i(t.holder % kShapeMen)] == Role::none || (level(h.ball, h.p) < 3.0f && h.kind(h.whom) == kKicksHigh))) return kPress;
  if (work != kPress) {                      // he goes too fast another way
    const float kmh = kmh_from(level({}, w.expected(h.me)), t.rate);
    if (kmh >= 11.0f && angle(direction(h.p, mine.meets_ball), w.on_pitch(h.me).facing) > ramp_down(kmh, 11.0f, 22.0f) * 20.0f + 45.0f) return kDelay;
  }

  const int32_t style = t.instructions[6];
  const float third = t.pitch.goal.line / 3.0f;
  float margin = ((ramp_down(along, third * -2.0f, -third) * 100.0f) * 5.0f) / 100.0f;
  if (style == 1 || h.alone()) margin = margin + static_cast<float>(w.frames(0.13f));
  const auto fifth = static_cast<float>(w.frames(0.2f));
  if (deep) margin = margin + fifth;
  if (work == kPress) margin = margin - fifth;
  if (d.ball_height > 3.0f) margin = std::max(fifth, margin);
  const int32_t action = h.kind(h.whom);
  if ((runs_with_ball(action) || on_his_feet(action)) && (action != 7 || h.he(h.whom).stops_ball) && (!kicks_in_play(action) || h.he(h.whom).plays_on) &&
      angle(w.on_pitch(h.me).facing, w.kept->to_ball(h.me)) < 120.0f && d.men[i(h.whom)].to_ball - mine.to_ball > margin)
    return kPress;
  const float his_way = level(h.ball, w.place(h.whom));
  if (!(his_way <= 1.5f || his_way + 3.0f <= level(h.ball, h.p))) return kPress;

  // The other one has the ball safely.
  if (has_open_way(w, d.ball_in_tenth)) return kDelay;
  if (style != 0 && style != 1) return h.early(5) && h.up * t.real_ball.x > 10.0f ? kPress : kDelay;
  const Vec3 goal{-h.up * t.pitch.goal.line, 0.0f, 0.0f};
  const float home = level_squared(t.real_ball, goal) < 1600.0f ? direction(h.ball, goal) : w.kept->goal(-h.up).ball_way;
  if (along > own && along - 4.0f > own && angle(home, direction(h.ball, h.p)) > ramp_down(level_squared(h.ball, h.p), 1.96f, 6.25f) * 45.0f + 45.0f) return kDelay;
  for (int32_t n = 0; n < kShapeMen; ++n) {  // somebody is behind him
    const int32_t other = t.player(n);
    if (n == man || !t.men[i(n)].on_pitch || level(h.p, w.place(other)) >= 15.0f) continue;
    const int32_t does = w.walker(other).work;
    const bool tight = t.attack_level < 3 || (*d.markers)[i(n)].alone != 0;
    if (!(does == Task::covers || does == kDelay || does == kCutsOff || (does == Task::base && t.attack_level >= 3) || (does == Task::marks && (!tight || t.men[i(n)].next_task == Task::covers)))) continue;
    const float near = ramp(along, 5.0f - pen_x, 15.0f - pen_x) * 6.0f + 6.0f, wide = deep ? -40.0f : work == kPress ? 15.0f : 0.0f;
    if (near * near >= level_squared(w.place(other), h.ball) && (wide + 90.0f > angle(home, direction(h.ball, w.place(other))) || does == kDelay)) return kPress;
  }
  return kDelay;
}

}  // namespace pes::match
