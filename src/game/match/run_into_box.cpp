#include "match/run_into_box.h"

#include <algorithm>
#include <cmath>

#include "math/ramp.h"
#include "match/action_groups.h"
#include "match/hold_before_line.h"
#include "match/holder_sight.h"
#include "match/pitch_lines.h"
#include "match/run_into_box_rules.h"
#include "match/walk_pace_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using namespace forming;
using math::ramp_down, math::ramp_up, math::turn, math::wrapped_degrees;

void BoxRun::mind_offside(const Vec3& to, int32_t& pace) {
  PaceRules rules(w, man, to, times);
  rules.pace = pace, rules.mind_offside(), pace = rules.pace;
}
// He must not be past the last man of the others when the ball is played. 0x140982CD0
void BoxRun::stay_onside(const Vec3& to, int32_t& pace) const {
  int32_t by = r.ball_man();
  if (!is_player(by)) by = t.nearest_to_ball;
  if (pace <= 1 || !is_player(by) || std::fabs(turn(w.home_way(), direction(own, to))) > 90.0f || !ahead(r.line, own.x, 0.0f)) return;
  const auto frames = static_cast<float>(r.frames_to_play(man, by));
  const int32_t last = last_two(w, 1 - t.side).first;
  float line = r.line;                       // and where the last of the others will be by then
  if (is_player(last)) {
    const Vec3& goes = w.on_pitch(last).velocity;
    line = math::table_sine(w.moves_to(last), std::sqrt((goes.y * goes.y + goes.x * goes.x) + goes.z * goes.z) * frames * 0.8f) + r.line;
  }
  const auto step_at = [&] { return pace == 4 ? w.metres_at(12.9f) : pace == 3 ? w.metres_at(22.5f) : pace == 2 ? w.metres_at(32.7f) : pace == 1 ? w.metres_at(72.0f) : speed; };
  while (pace > 1 && !ahead(line, own.x - frames * step_at() * up, 0.0f)) --pace;
}

// 0x14098E630
void BoxRun::wait_manner(RunOrder& order) {
  const Vec3& to = order.target;
  const float far = level_squared(own, to);
  int32_t pace = joining_pace(w, man, to, next_on_way(laid), times, {&r, &laid});
  if (pace < 3 && far > 25.0f) pace = 3;
  else if (pace < 2 && far > 1.0f) pace = 2;
  if (!ahead(to.x, own.x, -7.5f) && !ahead(ball.x, own.x, -3.0f)) pace = 4;
  mind_offside(to, pace), stay_onside(to, pace);
  const bool watches = pace != 4 && std::fabs(turn(direction(own, to), direction(own, ball))) >= 45.0f;
  const int32_t before = pace;
  mind_offside(to, pace);
  order.pace = pace, order.action = watches && (pace <= before || pace < 3) ? kWatches : kRuns;
}

// He need not wait for the ball to be played. 0x14098A240
bool BoxRun::times_his_run() const {
  const int32_t by = w.at_ball;
  if (r.cross_for(man) && pitch.goal_area_x - 3.0f > along() && is_player(by) && sends_ball(w.walker(by).action)) {
    const MarkPlayer& does = r.m.players[at(by)];
    if (does.touch < does.played || does.touch - does.played < w.frames(0.15f)) return false;
  }
  if (along() > pitch.penalty_area_x || ahead(r.line, own.x, -5.0f) || !is_player(by)) return true;
  return ahead(their_back, own.x, 3.0f) && ahead(w.place(by).x, own.x, 3.0f);
}
// So that he is there when the ball is. 0x1409877A0
int32_t BoxRun::pace_to_meet(const Vec3& to) {
  int32_t by = r.ball_man();
  const bool has_it = is_player(t.holder);
  if (!is_player(by)) by = t.nearest_to_ball;
  if (!is_player(by)) return 3;
  const int32_t kicks_in = r.frames_to_play(man, by);
  const float far = level(to, has_it ? w.place(by) : b.meets_ball[at(by)]);
  const int32_t flies = flight(to) + kicks_in, early = w.frames(0.3f);
  const PaceRules rules(w, man, to, times);
  int32_t pace = early + rules.frames_to(3) < flies ? (early + rules.frames_to(2) >= flies) + 2 : 4;
  const auto slow_enough = [&] {
    if (!has_it && ahead(up * pitch.goal_area_x, along_way(w.walker(me), own, kicks_in, speed, t.rate).x, -2.0f)) return 2;
    return pace;
  };
  if (pace >= 3 && in_penalty_area() && off_up(direction(own, to)) > 115.0f) {
    if (m.gets_free == 0 || far <= 3.5f) return 2;
    pace = 3;
    return slow_enough();
  }
  if (pace >= 4 && !r.through_for(man, true) && !r.cross_for(man) && ahead(ball.x, own.x, 0.0f) && along() > pitch.penalty_mark_x - 2.0f && std::fabs(own.z - to.z) < 4.0f && far > 18.0f) pace = 3;
  return pace < 3 ? pace : slow_enough();
}
// 0x140987360; the stages from 2 to 8 have rules of their own
int32_t BoxRun::pace(const Vec3& to) {
  if (m.stage == BoxStage::comes_up) return 2;
  if (m.stage == BoxStage::crosses_mate) return 3;
  int32_t pace = 4;
  if (times_his_run()) {
    pace = pace_to_meet(to);
    const int32_t before = pace;
    hold_before_line(r, man, laid, pace);
    if (before >= 4) run_with_last_man(r, man, laid, pace);
  }
  const float way = direction(own, to), off = off_up(way), x = along(), line = pitch.goal_area_x;
  if (pace < 4 && has_mate_at_post() && since() < w.frames(2.0f) && !r.beyond(man, 0.8f) && level_squared(own, to) >= 16.0f && off <= 70.0f) pace = 4;      // 0x140982750
  if (pace > 2 && line - 2.5f <= x && off <= 85.0f) pace = x > line - 0.5f ? 2 : 3;      // 0x140982850
  // Nobody has the ball yet: he must not run past it. 0x140982980
  const bool played_to_him = (w.touch_kind == 1 || w.touch_kind == 2 || w.touch_kind == 3 || w.touch_kind == 16) && r.m.kick_for == me;
  if (w.at_ball == me || played_to_him || pace <= 2 || is_player(t.holder)) return pace;
  if (x > line - 2.0f) return 2;
  if (pitch.penalty_area_x > x || (ball_along() > x && std::fabs(own.x - ball.x) > 7.0f) || off > 85.0f) return pace;
  if (!r.guarded(me, up_way, 70.0f, 10.0f, false) && !r.guarded(me, way, 70.0f, 10.0f, false)) return pace;
  const int32_t by = r.own_at_ball();
  return !is_player(by) || level_squared(w.place(by), ball) > 64.0f || x > ball_along() || off_up(w.on_pitch(me).facing) > 55.0f || r.guarded(by, up_way, 90.0f, 8.0f, false) ? 2 : pace;
}

// 0x140986CF0
int32_t BoxRun::action(const Vec3& to) const {
  if (m.stage == BoxStage::comes_up || m.stage == BoxStage::crosses_mate) return kWatches;
  if (m.stage != BoxStage::goes_in) return kRuns;
  const float far = level_squared(own, to), way = direction(own, to), still = doing == kWatches ? 1.0f : 0.0f;      // whoever does already goes on with it sooner
  if (m.pace <= 2 && far < 6.25f) return kWatches;
  if (far > 56.25f || ahead(own.x, to.x, 2.0f)) return kRuns;
  if (penalty_area_share(pitch, own, 6.0f) >= 1.0f - still * 0.1f && std::fabs(turn(way, direction(own, ball))) > 135.0f - still * 5.0f) return kWatches;
  return m.pace < 4 && off_up(way) > 120.0f - still * 5.0f ? kWatches : kRuns;
}

// What a man does who was told where to go but not how: whether his eyes stay on the ball. 0x1405C0150, and the fan before the own goal 0x1405C10B0
int32_t BoxRun::usual_action(const Vec3& to) const {
  if (w.shape().roles[at(man)] == Role::none) return t.part == 2 ? kRuns : kWatches;
  const bool watching = watches(doing);
  float watches_up_to = 0.0f;                // metres to his place
  if (r.s.has_ball) {
    const Vec3& goes = r.c.path->velocity;
    if (!is_player(t.holder) && in_lane(own, ball_now, math::direction_degrees(goes), 2.0f, level(ball_now, r.c.path->point(20).position))) watches_up_to = 100.0f;
  } else {
    const float before = up * own.x - up * ball_now.x, more = watching ? 1.0f : 0.0f;
    if (level_squared(ball_now, ball) < 25.0f && in_fan(own, ball, direction(ball, {-(up * pitch.goal.line), 0.0f, 0.0f}), 90.0f + more * 20.0f, 10.0f + more * 3.0f, 0.0f)) watches_up_to = 100.0f;
    else if (before < 0.0f || (before < 1.8f && watching))
      if (const float far = level(to, ball_now); far > 6.0f) watches_up_to = ramp_up(far, 6.0f, 12.0f) * 5.0f + 3.0f;
  }
  return watches_up_to > level(own, to) ? kWatches : kRuns;
}

// 0x14098E2A0
void BoxRun::manner(RunOrder& order, bool turns) {
  const Vec3& to = order.target;
  const float far = level_squared(own, to);
  order.action = kWatches;
  switch (m.stage) {
    case BoxStage::waits: return wait_manner(order);
    case BoxStage::drops_back:
      order.pace = far > 12.25f ? 3 : far > 3.24f ? 2 : 1;
      return mind_offside(to, order.pace);
    case BoxStage::stands: order.pace = 2; return;
    case BoxStage::along_line:
      order.pace = far >= 1.0f ? 2 : 1;
      mind_offside(to, order.pace);
      if (order.pace >= 3) order.action = kRuns;
      return;
    case BoxStage::as_told:
      order.pace = far >= 9.0f ? 4 : 2;
      if (far >= 9.0f || std::fabs(turn(direction(own, to), direction(own, r.c.looks_at[at(me)]))) <= (doing == kWatches ? 80.0f : 90.0f)) order.action = kRuns;
      return;
    case BoxStage::stops: order.pace = since() < w.frames(0.5f) ? 3 : 2; return;
    default:
      order.pace = m.pace = pace(to), order.action = action(to);
      if (turns && order.pace >= 2) order.action = kRuns;
  }
}

// With the ball at somebody's feet who looks at him he starts from a stand, straight away from whoever looks after him. 0x1409929C0
void BoxRun::break_away(RunOrder& order) const {
  const int32_t by = t.holder;
  if (r.c.players[at(me)].flag_3 || m.stage != BoxStage::goes_in || r.through_for(man, true) || r.cross_for(man) || !is_player(by)) return;
  const PitchPlayer& he = w.on_pitch(by);
  if (std::fabs(turn(he.facing, wrapped_degrees(w.pitch->bearing[at(by)][at(me)]))) > 90.0f || !young(0.5f) || broke_away(2.0f) || along() > pitch.penalty_area_x + 2.5f) return;
  if (speed > per_frame(12.0f, t.rate) && off_up(moves) < 40.0f) return;
  if (!ahead(ball.x, own.x, -4.0f) || !r.beyond(man, -4.0f) || level_squared(own, ball) < 100.0f) return;
  const Vec3 goes = w.expected(by);
  if (!ahead(ball.x, own.x, 4.0f) && off_up(w.moves_to(by)) < 45.0f && square(goes.z) + square(goes.x) > square(per_frame(18.0f, t.rate))) return;
  order.breaks_away = true, order.pace = 4, order.action = kRuns;
  if (per_frame(12.0f, t.rate) <= speed || std::fabs(turn(w.on_pitch(me).facing, direction(own, next_on_way(laid)))) >= 100.0f) order.pace = 1;
}

// 0x1409850E0
Vec3 BoxRun::looks(const Vec3& to) const {
  const auto between_ways = [](float from, float to_way, float share) { return turned_towards(from, to_way, std::fabs(turn(from, to_way)) * share); };
  const auto along_look = [&](float way) { return on_from(own, way, 10.0f); };
  const float to_ball = direction(own, ball), to_goal = w.kept->to_goal(me, up), from_goal = ramp_up(std::sqrt(w.kept->goal_squared(me, up)), 9.0f, 18.0f);
  Vec3 look = from_goal > 0.0f ? along_look(turned_towards(to_ball, to_goal, (std::fabs(turn(to_ball, to_goal)) * 0.7f) * from_goal)) : ball;
  if (m.stage == BoxStage::along_line) return m.action == kWatches ? along_look(up_way) : look;
  if (m.gets_free != 0) return off_up(direction(own, to)) > 80.0f ? along_look(between_ways(to_ball, to_goal, 0.4f)) : look;
  switch (m.stage) {
    case BoxStage::waits: return along_look(between_ways(to_ball, to_goal, ramp_up(along(), pitch.penalty_area_x - 20.0f, pitch.penalty_area_x - 3.0f) * 0.3f + 0.4f));
    case BoxStage::as_told: return along_look(between_ways(to_ball, to_goal, 0.5f));
    case BoxStage::drops_back: {
      const int32_t gone = since(), all = w.frames(0.8f);
      if (gone > 0 && gone >= all) return look;
      const float away = turned_towards(up_way, ball.z > 0.0f ? 0.0f : 180.0f, 30.0f);
      return along_look(between_ways(away, to_ball, gone > 0 ? static_cast<float>(gone) / static_cast<float>(all) : 0.0f));
    }
    case BoxStage::stops: return along_look(between_ways(to_goal, direction(own, ball), 0.5f));
    default: return look;
  }
}

RunOrder run_into_box(const RunIntoBoxSight& sight, int man, RunIntoBoxMemory& memory, RunTimes& times) {
  BoxRun run(sight, man, memory, times);
  RunOrder order;
  if (memory.stage == BoxStage::stops && run.since() > run.w.frames(2.0f)) {
    order.target = run.own, order.keeps_way = true, order.pace = 3, order.action = run.usual_action(order.target);
  } else {
    const bool anew = memory.post != run.r.post(man);
    memory.post = run.r.post(man);
    run.stages();
    run.place(order, anew);
    memory.target = order.target;
    bool turns = false;
    if (memory.stage < BoxStage::past_marker) turns = run.lay_corner(order);
    memory.corners = order.corners, memory.corner = order.corner, memory.bends = order.bends, memory.arrives_by = order.arrives_by;
    run.laid = order.keeps_way ? run.w.walker(run.me) : laid_way(order);
    run.manner(order, turns);
    memory.pace = order.pace, memory.action = order.action;
    run.break_away(order);
  }
  const float far = level_squared(run.own, order.target);
  const bool watches = run.doing == BoxRun::kWatches && memory.stage != BoxStage::stops;
  order.eases = watches && far < 2.25f, order.early = watches && far < 5.76f;
  order.looks_at = run.looks(order.target);
  order.style = order.action != BoxRun::kWatches || (memory.stage == BoxStage::drops_back && run.since() < run.w.frames(0.8f)) || !run.in_penalty_area() ? 8 : 2;
  return order;
}

}  // namespace pes::match
