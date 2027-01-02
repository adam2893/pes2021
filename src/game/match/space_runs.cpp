#include "match/space_runs.h"

#include <algorithm>
#include <bit>
#include <initializer_list>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/holder_sight.h"
#include "match/keeper_sends.h"
#include "match/pitch_lines.h"
#include "match/shape_turnover.h"
#include "match/team_tasks.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

namespace {
constexpr int32_t kWaits = 16;               // a task: he is ready for a pass (open)
constexpr float kFastPass = 20.8333339691162f;       // metres in a second: 75 km/h
constexpr bool one_of(int32_t v, std::initializer_list<int32_t> list) { return std::ranges::find(list, v) != list.end(); }
}  // namespace

// Of the whole team.

bool SpaceRuns::ball_is_settled() const {
  int32_t by = t.holder;
  if (!is_player(by)) {
    by = is_player(t.receiver) ? t.receiver : t.nearest_to_ball;
    if (!is_player(by) || by / kShapeMen != t.side) by = w.at_ball;
    if (!is_player(by) || w.kept->squared[i(by)] > 625.0f || std::abs(m.frame - m.touch_frame) < 4) return false;
  } else if (by / kShapeMen != t.side) {
    return false;
  }
  constexpr int32_t kTakesPenalty = 7;       // a kind of work (open)
  const int32_t action = w.walker(by).action;
  return !kicks_in_play(action) && !one_of(action, {16, 17, 18, 21}) && !kicks_in_play(plans_of(by).next_action) && w.walker(by).work != kTakesPenalty;
}
bool SpaceRuns::team_goes(bool counter) const {
  if (!t.has_ball || !ball_is_settled()) return false;
  if (t.told(6) && !counter && zone(ball) != 0 && !ahead(their_line(), ball.x, -12.0f)) return false;
  const int32_t by = w.at_ball;
  const bool in_own_half = is_player(by) && (by / kShapeMen == t.side ? up : -up) * ball.x <= 0.0f;
  if (!has_room() && !(counter && t.instructions[0] == 0) && in_own_half && !ahead(t.lines[i(t.side)].middle, ball.x, -6.0f) && s.chance_to_attack != 2 && wish(2) <= 0 && wish(1) <= 0 &&
      !(ball_up() >= -15.0f && w.play_frames >= w.frames(4.0f)))
    return false;
  if (ball_up() > pitch.goal.line - 10.0f && std::fabs(ball.z) > pitch.penalty_area_half_width) return false;
  return !w.keeper_kicks_out && !t.in_hands && (w.touch_kind != 3 || (m.touch_64 != 3 && m.touch_64 != 4));
}
bool SpaceRuns::somebody_at(int32_t stage) const {
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && task(n) == Run::chance && s.men[i(n)].stage == stage) return true;
  return false;
}

// Of one man.

bool SpaceRuns::gets_through_ball(int man) const {
  constexpr int32_t kThrough = 3;
  const int32_t by = is_player(t.holder) && t.holder / kShapeMen == t.side ? t.holder : t.nearest_to_ball;
  return is_player(by) && plans_of(by).kicks_for == mine(man) && plans_of(by).kicks_how == kThrough;
}
bool SpaceRuns::comes_back(int man) const {
  const Vec3& p = his(man);
  if (!beyond_now(man, -4.0f) || beside_toucher(man)) return false;
  if (!ball_at_feet()) return true;
  const int32_t by = own_at_ball();
  if (!is_player(by) || t.holder == by || opponents_near(by, 2.0f) || guarded(by, up_way, 90.0f, 6.5f, true)) return false;
  const float to_him = w.pitch->bearing[i(by)][i(mine(man))];
  if (std::fabs(turn(wrapped_degrees(to_him), w.on_pitch(by).facing)) < 95.0f && off_up(to_him) > 24.0f && w.pitch->distance_squared(mine(man), by) < 1024.0f) return false;
  const Vec3& at = w.place(by);
  return ahead(at, p, 5.0f) && !ahead(t.lines[i(1 - t.side)].back, at.x, -7.5f);
}
bool SpaceRuns::just_ran(int man) const {
  if (beyond(man, 0.3f) || !gets_through_ball(man)) return false;
  const int32_t stage = s.men[i(man)].stage;
  if (task(man) == Run::pulls_away && stage >= 9 && stage <= 11) return true;
  return is_run(w.men[i(man)].last_run) && way_lasts(man) <= w.frames(0.5f) && beyond(man, -6.5f);
}
bool SpaceRuns::goes_on_wing(int man) const {
  if ((w.touch_kind != 1 && w.touch_kind != 2) || m.touched_by != mine(man) || std::abs(m.frame - m.touch_frame) > w.frames(0.5f)) return false;
  const Vec3& p = his(man);
  const float wide = std::fabs(p.z), aside = apart(p, ball), deep = std::fabs(p.x - ball.x);
  if (pitch.penalty_area_half_width + 2.0f > wide || pitch.penalty_area_x - 2.0f > along(man) || std::fabs(ball.z) > wide) return false;
  return aside >= 2.0f && deep <= 15.0f && aside <= 15.0f && ball_up() <= along(man) && deep >= 2.5f && !beyond(man, -0.2f) && !t.told(10, mine(man));
}
bool SpaceRuns::goes_in_for_cross(int man) const {
  const Vec3& p = his(man);
  if (!plays(3, man) || !has_style(man, 5) || t.told(10, mine(man)) || pitch.penalty_area_half_width - 5.0f > std::fabs(p.z)) return false;
  if (sign(before.formation[0][i(man)].z) != sign(up * p.z)) return true;       // he has left his side already
  const int32_t by = w.at_ball;
  const float x = along(man), edge = pitch.penalty_area_x;
  if (beyond(man, -4.0f) || x > edge || !is_player(by) || !plays(3, by % kShapeMen) || !has_style(by % kShapeMen, 0)) return false;
  return pitch.penalty_area_half_width - ramp_up(ball_up(), edge - 12.0f, edge - 2.0f) * 6.0f <= std::fabs(ball.z) && x <= ball_up() && edge - 20.0f <= ball_up();
}
bool SpaceRuns::comes_out(int man) const {
  const int32_t by = t.holder, me = mine(man);
  if (wish(0) <= 0 || !is_player(by)) return false;
  const Vec3& p = his(man);
  const Vec3 then = plus(w.place(by), static_cast<float>(w.frames(0.3f)), w.on_pitch(by).velocity);
  if (pitch.penalty_area_x - 3.5f > up * then.x && !ahead(their_line(), then.x, -5.0f)) return false;
  const float deep = std::fabs(p.x - then.x);
  if (std::fabs(then.z) > 7.5f || apart(p, then) > 9.0f || deep > 7.5f || along(man) > up * then.x || deep < 1.0f || t.real_ball.y > 0.8f || somebody_at(25)) return false;
  const float across_him = p.z - then.z < 0.0f ? 180.0f : 0.0f;
  if (std::fabs(turn(across_him, w.moves_to(by))) > 70.0f || std::fabs(turn(across_him, m.players[i(by)].wants_to)) > 70.0f || w.walker(by).pace <= 2 || !guarded(me, up_way, 80.0f, 20.0f, false)) return false;
  if (worth(man, then) > 80.0f || is_taken(man, {line_at_pass(man), 0.0f, sign(then.z - p.z) * 5.0f + then.z}, false, true)) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (on_pitch(n) && n != man && mine(n) != by && std::fabs(his(n).x - then.x) <= 4.0f && apart(his(n), then) <= 6.0f) return false;
  return true;
}
int SpaceRuns::after_short_pass(int man) const {
  constexpr int32_t kShortPass = 1;          // a kind of the last touch
  if (w.touch_kind != kShortPass || m.touched_by != mine(man) || std::abs(m.frame - m.touch_frame) > w.frames(0.5f) || a.wants_return[i(man)] <= 0) return 0;
  const Role plays_as = role(man);
  if (plays_as < Role::centre_midfielder && !(plays_as == Role::full_back && has_style(man, 18))) return 0;
  if (plays_as < Role::second_striker && (has_style(man, 4) || has_style(man, 13))) return 0;
  const Vec3& p = his(man);
  const float far = level_squared(p, ball), edge = pitch.penalty_area_x, x = along(man);
  if (far > 400.0f || far < 25.0f) return 0;
  if (goes_before_goal(man)) return 22;
  if (std::fabs(ball.z) > pitch.penalty_area_half_width || edge - 12.0f > ball_up() || (edge > ball_up() && !ahead(their_line(), ball.x, -10.0f))) return 0;
  if ((x > ball_up() && std::fabs(p.x - ball.x) > 1.5f) || pitch.goal_area_half_width + 2.0f > std::fabs(p.z) || edge - 17.0f > x || x > edge + 2.0f) return 0;
  if (off_up(direction(p, ball)) < 20.0f || sign(0.0f - p.z) != sign(ball.z - p.z) || somebody_at(5)) return 0;
  return goes_round_ball(man) ? 20 : goes_past_line(man) ? 21 : 0;
}
bool SpaceRuns::goes_before_goal(int man) const {
  const int32_t me = mine(man), by = own_at_ball();
  const Vec3& p = his(man);
  if (std::fabs(ball.z) > 10.0f || pitch.penalty_area_x - 15.0f > ball_up() || !ahead(their_line(), ball.x, -5.0f)) return false;
  const float to_ball = direction(p, ball), far = level_squared(p, ball);
  if (off_up(to_ball) > 65.0f || far < 100.0f || far > 324.0f || !is_player(by)) return false;
  if (std::fabs(turn(w.on_pitch(by).facing, wrapped_degrees(w.pitch->bearing[i(by)][i(me)]))) > 70.0f || guarded(me, up_way, 80.0f, 5.0f, true)) return false;
  const int32_t marker = by / kShapeMen == t.side ? follower(by % kShapeMen) : kNone;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n);
    if (!w.on_pitch(q).takes_part || q == marker || up * w.place(q).x > up * ball.x) continue;
    if (std::fabs(turn(to_ball, wrapped_degrees(w.pitch->bearing[i(me)][i(q)]))) <= 80.0f && in_lane(w.place(q), p, to_ball, 2.0f, std::sqrt(far))) return false;
  }
  return true;
}
bool SpaceRuns::goes_round_ball(int man) const {
  const Vec3& p = his(man);
  const int32_t me = mine(man);
  if (!ahead(p, ball, 4.0f)) return false;
  const float to_ball = direction(p, ball);
  if (off_up(to_ball) > 80.0f) return false;
  const float from_goal = wrapped_degrees(wrapped_degrees(w.kept->goal(up).from[i(me)] + 180.0f));
  if (up * sign(turn(from_goal, to_ball)) * sign(p.z) < 0.0f) return true;
  const float past = direction(p, {ball.x, ball.y, sign(ball.z - p.z) * 6.5f + ball.z});
  return !guarded(me, past, 40.0f, 12.0f, false, 1.0f) && w.count_in_fan(t.side, p, past, 60.0f, 12.0f, 0.0f, true) == 0 && has_diagonal(man);
}
bool SpaceRuns::has_diagonal(int man) const {
  const Vec3& p = his(man);
  const PitchCells& cells = *b.cells;
  Vec3 past{ball.x, ball.y, sign(ball.z - p.z) * 6.5f + ball.z};
  go(past, direction(p, past), 10.0f);
  float way = direction(p, past);
  for (int k = 0; k < 9; ++k) {
    way = wrapped_degrees(wrapped_degrees(way) + 2.0f);
    if (off_up(way) > 75.0f) continue;
    Vec3 from = p, to = p;
    go(from, way, 4.0f), go(to, way, 15.0f);
    for (const int16_t cell : cells.with_room(cells.on_way(from, to), 100)) {
      const Vec3 at = cells.centre(cell);
      const float far = level_squared(at, ball);
      if (far < 42.25f || w.side_within(1 - t.side, at, 2.5f, 0) != 0 || others_in_fan(ball, direction(ball, at), 30.0f, std::sqrt(far), 0.0f, true)) continue;
      if (!others_in_fan(p, way, 24.0f, level(p, at) + 4.0f, 0.0f, true)) return true;
    }
  }
  return false;
}
bool SpaceRuns::goes_past_line(int man) const {
  const Vec3& p = his(man);
  if (std::fabs(ball.z) > pitch.penalty_area_half_width - 2.0f || ball_up() > pitch.penalty_area_x + 3.0f) return false;
  const Vec3 near_post{up * pitch.goal.line, 0.0f, sign(p.z) * pitch.goal.half_width};
  if (std::fabs(turn(direction(p, near_post), direction(p, ball))) < 20.0f) return false;
  const std::optional<Vec3> meets = ways_cross({line, 0.0f, 10000.0f}, {line, 0.0f, -10000.0f}, p, {up * pitch.goal.line, 0.0f, 0.0f});
  return meets && !is_taken(man, *meets, false, true);
}

bool SpaceRuns::others_come_first(int man) const {
  const int32_t by = own_at_ball(), me = mine(man);
  if (is_player(t.holder) || !is_player(by)) return false;
  const Vec3 &p = his(man), &at = w.place(by);
  if (!beyond(man, -6.0f) && (at.x * up > p.x * up || std::fabs(p.x - at.x) < 8.0f)) return false;
  const float frames = c.defenders->men[i(me)].to_ball;
  const Vec3 then = plus(p, frames, w.on_pitch(me).velocity);
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t q = other(n), work = w.walker(q).work;
    if (!w.on_pitch(q).takes_part || (!c.players[i(q)].steered && (work < 51 || work > 53))) continue;
    if (level(then, plus(w.place(q), frames, w.on_pitch(q).velocity)) < 36.0f) return false;      // the original compares metres with 36, which looks like a square
  }
  return true;
}
bool SpaceRuns::behind_back(int man) const {
  constexpr int32_t kTableDribble = 72;
  const int32_t by = own_at_ball();
  if (!is_player(by) || (!a.turns[i(by)] && w.walker(by).action != kTableDribble)) return false;
  Vec3 to = his(man);
  if (level_squared(to, ball) < 100.0f) return false;
  go(to, up_way, 10.0f);
  return std::fabs(turn(direction(ball, to), w.on_pitch(by).facing)) >= 45.0f || level_squared(ball, to) >= 484.0f;
}
bool SpaceRuns::hides_well(int man) const {
  if (!has_style(man, 3)) return true;
  const Vec3& p = his(man);
  if (ahead(ball, p, 12.0f)) return false;
  const float edge = pitch.penalty_area_x, x = along(man);
  if (level_squared(p, ball) > 324.0f || std::fabs(p.z) > pitch.goal_area_half_width + 2.0f || (edge > x && !beyond(man, -6.5f)) || edge - 15.0f > x || !ahead(ball, p, 3.0f)) return true;
  if (off_up(direction(ball, p)) > 65.0f) return true;
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part && t.other_roles[i(n)] != Role::none && cuts_way(ball, p, p, w.place(other(n)), kFastPass, t.rate) >= 0.0f) return true;
  return false;
}
bool SpaceRuns::can_be_found(int man) const {
  const int32_t by = t.holder;
  if (!is_player(by) || (plays_as(man) < Role::side_midfielder && plays_as(man) != Role::full_back)) return false;
  if (off_up(w.on_pitch(by).facing) > 75.0f || opponents_near(by, 3.5f)) return false;
  const float way = w.pitch->bearing[i(by)][i(mine(man))];
  const Vec3 &p = his(man), &at = w.place(by);
  if (guarded(by, way, 90.0f, 6.0f, true) || std::fabs(at.z) > 10.0f || (!beyond(man, -5.5f) && pitch.penalty_area_x - 8.0f > along(man))) return false;
  if ((off_up(way) < 28.0f && apart(p, at) < 12.0f) || std::fabs(p.z) < 10.0f) return false;
  for (int n = 0; n < kShapeMen; ++n)
    if (w.on_pitch(other(n)).takes_part && t.other_roles[i(n)] != Role::none && cuts_way(at, p, p, w.place(other(n)), kFastPass, t.rate) >= 0.0f) return true;
  return false;
}

bool SpaceRuns::may_begin(int man, bool quick, bool settled, int beside, float farther) const {
  constexpr int kMostBeside = 3;
  const Vec3& p = his(man);
  const int32_t me = mine(man), by = w.at_ball;
  if (along(man) > pitch.penalty_mark_x || !settled) return false;
  const bool free_forward = is_free_forward(man), near_toucher = beside_toucher(man);
  const int last = rank(w.kept->goal(up).along, man);
  const auto& own = t.lines[i(t.side)];
  const bool behind_midfield = up * t.real_ball.x < up * own.front && up * t.real_ball.x < up * own.middle;
  if (last >= 2 && zone(t.real_ball) != 0 && behind_midfield && !near_toucher && !ahead(ball, p, -5.0f)) return false;
  const Role plays = plays_as(man);
  if (a.backs_wait && plays <= Role::centre_midfielder) return false;
  const bool stays = plays == Role::full_back && !has_style(man, 17), from_midfield = plays >= Role::centre_midfielder || stays;
  const bool enough = beside <= kMostBeside && from_midfield;
  if (!enough) {
    float far = (t.instructions[1] != 0 ? 15.0f : 21.0f) + ramp_down(apart(p, ball), 12.0f, 30.0f) * 5.0f;
    if (wish(2) > 0) far = std::max(24.0f, far);
    if (free_forward) far = 26.0f;
    far += farther;
    if (can_be_found(man)) far = std::clamp(far, 22.0f, 1000.0f);
    far = std::min(37.0f, far);
    if (quick) far = std::max(35.0f, far);
    if (ball_from_outside(by % kShapeMen)) far = std::clamp(far, 24.0f, 1000.0f);
    if (std::fabs(p.x - ball.x) > far + farther) return false;
  }
  if (apart(p, ball) > 42.0f) return false;
  const auto sees_him = [&] {
    return plays > Role::defensive_midfielder && std::fabs(turn(direction(ball, p), w.on_pitch(by).facing)) <= 45.0f && !guarded(me, up_way, 80.0f, 30.0f, true) && level_squared(ball, p) >= 400.0f;
  };
  if (!enough && last > 1 && !near_toucher && !has_style(man, 9) && !sees_him() && !ahead(t.lines[i(1 - t.side)].back, p.x, -a.from_line - (quick && (plays >= Role::centre_midfielder || plays == Role::full_back) ? 15.0f : 0.0f))) return false;
  if (may_go_in(man, false)) return false;
  if (alone_ahead(man) && beyond(man, -2.4f) && level_squared(ball, p) > 576.0f) {
    const Neighbour& nearest = w.pitch->near[i(me)][i(1 - t.side)][0];
    if (!is_player(nearest.player) || nearest.distance_squared > 225.0f) return false;
  }
  if (!is_player(t.holder) && w.kept->squared[i(by)] > 49.0f && ahead(ball, p, 15.0f)) return false;
  return hides_well(man) && !others_come_first(man) && !behind_back(man);
}

SpaceCandidates SpaceRuns::candidates(SpaceRunMemory& memory) const {
  SpaceCandidates out;
  if (!t.has_ball || t.part != 1) memory = {};
  const int32_t by = w.at_ball;
  if (s.chance_to_attack == 0) return out;
  const bool settled = team_goes(false);
  if (!t.has_ball || !is_player(by)) return out;
  if (is_player(memory.called)) {
    int n = 0;
    while (n < kShapeMen && !(on_pitch(n) && task(n) == Run::chance && manner(n, 0) == 2)) ++n;
    if (n < kShapeMen) memory = {mine(n), m.frame};
    else if (by != memory.called) memory.called = kNone;
  }
  // The longer he can pass, the farther away they begin.
  const float farther = t.instructions[1] == 0 && is_player(t.holder) ? ramp_up(static_cast<float>(a.far_passes + (a.far_passer ? 10 : 0)), 75.0f, 95.0f) * 18.0f : 0.0f;
  const int beside = std::popcount(beside_ball_line());
  const bool quick = quick_counter(), flies = w.touch_kind == 3 && w.touch_detail == 5 && level_squared(t.real_ball, ball) > 16.0f;
  for (int n = 0; n < kShapeMen; ++n) {
    const int32_t does = now[i(n)].task;
    if (!on_pitch(n) || (!outranks(Run::chance, does, w.men[i(n)]) && does != Run::overlap) || (flies && does == kWaits)) continue;
    if ((through_for(n, true) || cross_for(n)) && (does == Run::diagonal || does == Run::to_cross || does == Run::overlap)) continue;
    const auto goes = [&](int SpaceCandidates::*which) { out.men |= 1U << n, out.*which = n; };
    if (just_ran(n)) {
      out.men |= 1U << n;
      continue;
    }
    if (!is_free_to_run(n, Run::chance)) continue;
    if (goes_on_wing(n)) {
      goes(&SpaceCandidates::past_wing);
      continue;
    }
    if (goes_in_for_cross(n)) {
      goes(&SpaceCandidates::wing_play);
      continue;
    }
    const auto free = [](int which) { return which == kNone; };
    if (!is_player(memory.called) && free(out.round_ball) && free(out.past_line) && free(out.before_goal) && comes_out(n)) {
      goes(&SpaceCandidates::beside_holder);
      continue;
    }
    if (const int returns = free(out.beside_holder) ? after_short_pass(n) : 0; returns != 0) {
      goes(returns == 20 ? &SpaceCandidates::round_ball : returns == 21 ? &SpaceCandidates::past_line : &SpaceCandidates::before_goal);
      continue;
    }
    if (does != Run::overlap && s.may_join[i(n)] && !s.keeps_out[i(n)] && may_begin(n, quick, settled, beside, farther)) out.men |= 1U << n;
  }
  return out;
}

}  // namespace pes::match
