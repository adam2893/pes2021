// With the ball but without a step: standing, the start out of standing, running after a ball that is ahead, stopping it. And the frame as a whole.
#include <algorithm>
#include <cmath>

#include "match/contact_judge.h"
#include "match/player_dribble_rules.h"
#include "match/player_table_dribble.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_down;
using math::ramp_up;

int32_t clip_of_run(RunSet set, float pace) {
  if (set == RunSet::adjust) return pace < 0.3f ? 3144 : pace < 0.9f ? 3145 : 3133;
  if (set == RunSet::near_ball_sprint) return pace < 0.3f ? 3011 : pace < 0.9f ? 2882 : 3142;
  return pace < 0.3f ? 3011 : pace < 0.9f ? 3077 : 3133;
}

namespace {
constexpr int32_t kStandRow = 1030, kIdleRow = 1031, kLookRow = 1032, kAheadColumn = 9;
constexpr float kMovingFade = 0.16666667f;

constexpr int32_t kTouchByTable = 7;   // MoveMatch::touch_kind after a touch of the dribble by the table
int32_t pace_class(float pace) { return pace >= 0.71f ? 2 : pace >= 0.55f ? 1 : 0; }
Vec3 normal(const Vec3& v) {
  const float l = length(v);
  return l != 0.0f ? Vec3{v.x / l, v.y / l, v.z / l} : Vec3{};
}
}  // namespace

void DribbleRules::start(const ClipStart& clip) { result.clip = clip, p.clip = clip.clip, p.mirrored = clip.mirrored; }

bool DribbleView::body_low(int32_t part) const { return s.around.head.y <= kBodyHeights[static_cast<size_t>(part)] * body(); }

float DribbleRules::nearest_distance() const {
  const int32_t other = opponent(0.0f, 0.0f, 360.0f);
  for (const MoveOpponent& o : s.around.opponents)
    if (o.player == other && other <= 21) return std::sqrt(o.distance_squared);
  return 0.0f;
}

void DribbleRules::frame() {
  if (s.around.match.ball_owner != s.around.player) {
    result.leaves_for = 2;
    return;
  }
  if (d.step == DribbleStep::entering) judge_pace();
  prepare();
  switch (d.step) {
    case DribbleStep::entering: begin_dribble(); break;
    case DribbleStep::waiting: wait(false); break;
    case DribbleStep::waiting_2: end_wait(); break;
    case DribbleStep::first_step:
    case DribbleStep::stepping:
    case DribbleStep::changed_step:
    case DribbleStep::faster_step:
    case DribbleStep::stopping_ball:
    case DribbleStep::close_step:
    case DribbleStep::after_check:
    case DribbleStep::after_slow_check:
    case DribbleStep::step_24: stepping(); break;
    case DribbleStep::checking:
    case DribbleStep::checking_other_foot: checking(); break;
    case DribbleStep::slow_checking:
    case DribbleStep::slow_checking_other_foot: slow_checking(); break;
    case DribbleStep::turning_to_point: turning_to_point(); break;
    case DribbleStep::stopping_turn: stopping_turn(); break;
    case DribbleStep::running_after: running_after(); break;
    case DribbleStep::closing_in: closing_in(); break;
    case DribbleStep::turning_after: turn_after(); break;
    case DribbleStep::catching_up: catching_up(); break;
    case DribbleStep::received: end_reception(); break;
    case DribbleStep::received_moving: go_on_from_reception(); break;
    case DribbleStep::step_19: break;   // the original has no rule for it either
  }
  judge_run();
  show_run();
}

void DribbleRules::judge_run() {
  if (d.step == DribbleStep::catching_up) {
    const float ahead = ahead_kmh();
    if (ahead > 22.0f) d.pace = 2;
    else if ((ahead < 22.0f && d.pace == 2) || (ahead >= 16.0f && d.pace == 0)) d.pace = 1;
    return;
  }
  if (!step_is({1, 7, 8})) return;
  if (s.around.kmh > 28.0f) d.pace = 2;
  else if (s.around.kmh >= 16.0f && d.pace == 0) d.pace = 1;
}

void DribbleRules::show_run() {
  const float pace = s.around.playing_pace;
  if (!step_is({7, 8}) || pace < 0.0f) return;
  if (const int32_t clip = clip_of_run(p.memory.run_set, pace); p.clip != clip) p.clip = clip, result.shown_clip = clip;
}

void DribbleRules::begin_dribble() {
  d.play_speed = play_speed(s.abilities.acceleration, pace_asked());
  d.goal_way = d.way = d.meant_way = math::wrapped_degrees(p.facing);
  d.series = DribbleSeries::normal;
  d.turn_class = 9, d.strength = 1.0f, d.looks = 3, d.touched = 3, d.begun_with_manner = false;
  if (d.pace != 3 && d.pace != 0) {
    new_step(false, true);
    return;
  }
  d.pace = 0;
  const Vec3 step = s.around.ball.step(static_cast<int32_t>(rate() * 0.15f), rate());
  if (kmh_from(std::sqrt(step.x * step.x + step.z * step.z), rate()) <= 2.5f) {
    enter(DribbleStep::waiting);
    stand();
  } else {
    wait(false);
  }
}

void DribbleRules::stand() {
  const anim::Choice clip = choice(kStandRow, kAheadColumn);
  if (p.clip == clip.clip) return;
  d.pace = 0;
  const Vec3 left = from_body(s.around.left_foot), right = from_body(s.around.right_foot);
  // The original cuts the distances to the side to whole metres before it compares them, so they count from 1 m on.
  const bool wide = std::fabs(right.x) >= 1.0f || std::fabs(left.x) >= 1.0f || right.z < -0.3f || left.z < -0.3f;
  start({clip.clip, false, wide ? 0.3f : 0.2f});
}

void DribbleRules::end_wait() {
  if (passes(blend_out(p.clip))) {
    start({choice(kIdleRow, kAheadColumn).clip, false, 0.2f});
    enter(DribbleStep::waiting);
  }
  wait(false);
}

// He has just brought the ball under control.
void DribbleRules::end_reception() {
  if (passes(blend_out(p.clip))) {
    start({choice(nearest_distance() <= 10.0f ? kStandRow : kIdleRow, kAheadColumn).clip, false, 0.2f});
    return enter(DribbleStep::waiting);
  }
  const float distance = level(w.ball, p.position);
  d.play_speed = play_speed(s.abilities.acceleration, pace_asked());
  if (!w.stops && !w.next_26 && order.manner != 2) return start_stepping(false);
  if (ball_comes_to_him() && distance < 0.8f && stop_coming_ball()) return;
  if (w.looks == 2 && distance < 1.0f) {
    const bool level_ball = std::fabs(ball_rise_kmh()) < 6.0f;
    if (turn_to_point(level_ball && ball_kmh() >= 2.0f && w.ball.y <= ball_height(), level_ball)) return;
  }
  if (distance <= 1.0f || (s.around.last_action == 68 && order.speed == 0.0f && order.manner != 2)) return;
  run_after();
  enter(DribbleStep::running_after);
}

// The same, but he took the ball with him: how fast he is decides whether he goes on with steps, starts anew or runs.
void DribbleRules::go_on_from_reception() {
  const int32_t now = played(), out = blend_out(p.clip);
  const auto cancels = animation.info.cancels.of(p.clip);
  const int32_t first = cancels.empty() ? out : frame_of(cancels.front().frame), second = cancels.size() > 1 ? frame_of(cancels[1].frame) : out;
  const float angle_of_clip = turn_angle(p.clip, p.mirrored), ball_speed = ball_kmh();
  int32_t to = turn_to(p.clip);
  if (angle_of_clip == 0.0f && to > out) to = 0;
  if (s.around.match.phase == 1 && now >= to && ball_speed > 1.0f) {
    end_spin();
    const float way = direction(ball_in(1), ball_in(2));
    if (std::fabs(turn_between(p.facing, way)) <= 90.0f) face(math::wrapped_degrees(turned_towards(p.facing, way, 0.25f)));
  }
  const float ahead = last_kmh_ahead();
  const bool turns_back = std::fabs(w.turn) > 112.5f;
  enum class Speed { slow, walks, runs, sprints } speed = Speed::slow;
  if (ahead >= (turns_back ? 11.0f : 8.0f) && std::fabs(side_of_steps()) <= 67.5f) speed = ahead < (turns_back ? 13.5f : 11.0f) ? Speed::walks : ahead < 22.0f ? Speed::runs : Speed::sprints;
  if ((w.looks == 1 || w.looks == 2) && stop_step(true)) return;

  const Vec3 ball = ball_in(1);
  const float distance = level(ball, p.position);
  bool runs = now >= out;
  if (const float near = p.clip >= 1203 && p.clip <= 1208 ? 0.15f : 0.25f, ahead_of_him = from_body(ball).z; now >= first && ball_speed < 8.0f && ahead_of_him < near) {
    if (take_on()) return;
    if (ahead_of_him < near * 0.8f) runs = true;
  }
  if (((w.stops && w.looks == 0 && distance < 1.3f) || (now > first && distance < 1.0f)) && now > second && std::fabs(turn_between(p.facing, direction(p.position, ball))) < 90.0f) runs = true;
  if (runs) {
    d.pace = speed == Speed::sprints ? 2 : speed == Speed::runs;
    run_after();
    return enter(DribbleStep::running_after);
  }
  if (angle_of_clip != 0.0f && now < first) return;
  if (speed != Speed::slow) {
    new_step(w.stops && w.looks == 0 && !w.shields);
  } else if ((!w.stops || w.looks == 3) && !order.chases && !w.next_26 && order.manner != 2) {
    if (w.shields) return void(go_over_to_table(false));
    start_stepping(true);
  }
}

void DribbleRules::wait(bool stay) {
  const float distance = level(w.ball, p.position), ball_speed = ball_kmh();
  d.play_speed = play_speed(s.abilities.acceleration, pace_asked());
  steer_after_ball();
  if (!w.stops && !order.chases && !w.next_26) return start_stepping(stay);
  if (ball_speed > 2.0f && ball_comes_to_him() && (order.chases ? 0.6f : 0.8f) > distance) {
    const float way = direction(p.position, w.look_at), turn = turn_between(p.facing, way);
    const int32_t column = turn_class(turn);
    const anim::Choice clip = choice(stopping_row(), column);
    d.series = DribbleSeries::halt;
    if (const std::optional<int32_t> from = start_for_low_ball(clip.clip)) {
      Plan plan{.clip = clip.clip, .start = clip_frames(*from), .ball = w.ball, .way = p.facing, .mirrored = clip.mirrored};
      plan.place = place_for_ball(animation, clip.clip, clip.mirrored, 0, {p.position, p.facing, last_step(), body(), rate()}, math::wrapped_degrees(p.facing), w.ball);
      begin(plan, way, column, turn, p.facing, w.pace, false, false);
      return enter(DribbleStep::stopping_turn);
    }
  }
  if (w.looks == 2 && distance < 1.0f) {
    const bool level_ball = std::fabs(ball_rise_kmh()) < 6.0f && ball_in(1).y <= 0.43474373f;
    if (turn_to_point(level_ball && ball_speed >= 2.0f && w.ball.y <= ball_height(), level_ball) || stay) return;
    stand();
    return enter(DribbleStep::waiting);
  }
  const bool gives_up_early = s.around.height / 100.0f > w.ball.y && (w.next_26 || order.manner == 2);
  if (distance > (gives_up_early ? 0.1f : 1.0f) && (s.around.last_action != 68 || order.speed != 0.0f || order.manner == 2) && !stay) {
    if (d.step == DribbleStep::turning_after) {
      run_after();
      return enter(DribbleStep::running_after);
    }
    return turn_to_ball(turn_between(p.facing, direction(p.position, ball_in(static_cast<int32_t>(rate() * 12.0f / 60.0f + 0.5f)))), distance, d.play_speed);
  }
  if (d.step == DribbleStep::waiting_2 || stay) return;
  const int32_t idle = choice(kIdleRow, kAheadColumn).clip;
  if (p.clip != idle && nearest_distance() > 10.0f && !s.crossfades) {
    d.pace = 0;
    start({choice(kLookRow, kAheadColumn).clip, false, 0.2f});
    return enter(DribbleStep::waiting_2);
  }
  if (wait_for_opponent(distance, ball_speed)) return;
  if (nearest_distance() > 10.0f && p.clip == idle) return;
  stand();
  enter(DribbleStep::waiting);
}

// He turns towards a ball that he cannot step to.
void DribbleRules::turn_to_ball(float side, float distance, float speed) {
  int32_t row = 1380;
  if (distance < 1.25f && nearest_distance() > 7.0f && w.pace != 2) row = 1377;
  const int32_t column = nearest_column(row, side);
  const anim::Choice clip = choice(row, column);
  start({clip.clip, clip.mirrored, kMovingFade, speed});
  enter(DribbleStep::turning_after);
}

int32_t DribbleRules::earliest_start() const {
  const float skill = ability_share(static_cast<float>(s.abilities.dribbling));
  return std::clamp(std::min(static_cast<int32_t>(skill * skill * 5.0f), 4) + 6, 0, 10);
}

int32_t DribbleRules::can_begin(float aim, int32_t speed_class, bool traps) const {
  const int32_t pace = pace_asked(), begins = earliest_start();
  const float speed = play_speed(s.abilities.acceleration, 1);
  const int32_t in = static_cast<int32_t>(static_cast<float>(clip_frames(20) - clip_frames(0)) / speed + 0.5f), n = in < 1 ? clip_frames(20) : in;
  const Vec3 ball = ball_in(n + 1);
  if (too_high(ball)) return 8;
  const bool stands = speed_class == 0;
  const float to_ball = direction(p.position, ball), from = stands ? p.facing : turned_towards(p.facing, to_ball, 11.25f);
  float turn = turn_between(from, aim);
  int32_t column = turn_class(turn), row = 0;
  DribbleSeries series = DribbleSeries::normal;
  if (stands) {
    series = DribbleSeries::start, row = starting_row(pace, false, turn, ball, false);
  } else {
    const bool swapped = swapped_for(column, ball, Foot::natural);
    if (speed_class <= 3 && pace == 2) row = speeding_row(1, swapped, column, turn, false, false);
    if (speed_class <= 3 && pace == 2 && choice(row, column).clip >= 0) series = DribbleSeries::speeding_up_2;
    else row = running_row(pace, swapped, column, turn, true);
    if (choice(row, column).clip < 0) column = column_beside(animation.choices, row, column), turn = column_angle(column);
  }
  const anim::Choice clip = choice(row, column);
  if (!straight(column)) turn = rest_of_turn(clip.clip, clip.mirrored, turn, false);
  Plan plan{.clip = clip.clip, .frames = n, .ball = ball, .way = (stands ? to_ball : from) + turn, .play_speed = speed, .mirrored = clip.mirrored};
  if (stands) plan.start = clip_frames(begins), plan.frames = frames_to_touch(speed, begins, clip.clip);
  return judge(plan, series, column, pace, false, traps);
}

// The first step out of standing or slow running.
void DribbleRules::start_stepping(bool stay) {
  const float speed = d.play_speed = play_speed(s.abilities.acceleration, pace_asked());
  int32_t start_at = earliest_start();
  int32_t n = static_cast<int32_t>(static_cast<float>(clip_frames(20) - clip_frames(start_at)) / speed + 0.5f);
  if (n < 1) n = clip_frames(20);
  Vec3 ball = ball_in(n + 1);
  const float distance = level(ball, p.position);
  if (w.shields) {
    if (go_over_to_table(false) || !s.table) return;
  } else if (takes_high_ball()) {
    return;
  }
  const float to_ball = std::fabs(turn_between(p.facing, direction(p.position, ball)));
  const float from = turned_towards(p.facing, direction(p.position + last_step(), ball), 90.0f);
  const float turn = turn_between(from, w.way);
  const int32_t column = turn_class(turn), pace = w.pace;
  const bool swapped = swapped_for(column, ball, Foot::near_ball), at_opponent = runs_at_opponent(pace, column);
  bool beside = false;
  if (pace == 2) {
    if (const int32_t other = opponent(0.0f, 0.0f, 30.0f); other <= 21) {
      const float ahead = static_cast<float>(clip_frames(20, d.play_speed));
      const MoveNeighbour& me = s.around.players[static_cast<size_t>(s.around.player)];
      const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
      beside = level(plus(me.position, ahead, me.step), plus(him.position, ahead, him.step)) < 1.0f && one_of(column, {5, 6, 11, 12});
    }
  }
  const int32_t row = at_opponent ? 1139 - swapped : beside ? 819 : starting_row(pace, swapped, turn, ball, w.long_touch);
  const bool high = ball.y > ball_height();
  const anim::Choice clip = choice(row, column);
  if (column < 3 || column > 14) start_at = std::min(start_at, turn_from(clip.clip));   // compares frames of 60 with frames of the match, as the original does
  const int32_t begins = static_cast<int32_t>((1.0f - ramp_up(to_ball, 22.5f, 90.0f)) * static_cast<float>(start_at));
  Plan plan{.clip = clip.clip, .start = clip_frames(begins), .frames = frames_to_touch(speed, begins, clip.clip), .play_speed = speed, .mirrored = clip.mirrored};
  ball = plan.ball = ball_in(plan.frames + 1);
  plan.way = way_of_step(clip.clip, clip.mirrored, column, turn, from, false);
  const int32_t reason = judge(plan, DribbleSeries::start, column, pace, false);
  float near = row == 805 || row == 806 ? 1.2f : 0.5f;
  bool reaches = reason == 0, far = false;
  if (s.table && w.shields && !(s.around.match.touch_kind == kTouchByTable ? gait_stands(s.table->situation.gait) : d.next_pace == 0)) {   // no movement of the table fits, and he does not stand
    near = 0.5f, reaches = reaches && distance <= 0.5f, far = distance >= 0.85f;
  }
  // The second condition looks at one axis of the pitch only; so does the original.
  if (!high && (reaches || (near >= distance && std::fabs(p.position.x - plan.place.x) < 0.4f && reason != 8))) {
    const bool faced = d.series == DribbleSeries::halt_and_face && !(pace == 2 && beside);
    d.series = pace == 2 ? faced ? DribbleSeries::start_12 : DribbleSeries::start_fast : faced ? DribbleSeries::start_11 : DribbleSeries::start;
    begin(plan, w.way, column, turn, from, pace, false, swapped);
    return enter(DribbleStep::first_step);
  }

  const float ahead = last_kmh_ahead(), side = turn_between(p.facing, direction(p.position, ball));
  const float most = ramp_up(distance, 1.0f, 1.25f) * 11.25f + 11.25f;
  const float closer = ball_in(1).y > 0.5f || ball_in(static_cast<int32_t>(rate() * 10.0f / 60.0f + 0.5f) + 1).y > 0.5f || ball_comes_to_him() ? 0.0f : -0.5f;
  if (stay) {
    if (distance > 1.0f && ahead < 13.5f && in_the_way(static_cast<int32_t>(rate() * 12.0f / 60.0f + 0.5f), column, turn, pace)) new_step(true);
    return;
  }
  if (!far && d.step != DribbleStep::turning_after && !(std::fabs(side) <= most && ahead >= 0.0f) && distance > 0.9f) return turn_to_ball(side, distance, 1.0f);
  if (distance > closer + 1.0f && !step_is({7, 8, 13})) {
    run_after();
    return enter(DribbleStep::running_after);
  }
  if (d.step == DribbleStep::closing_in) return;
  stand();
  enter(DribbleStep::waiting);
}

void DribbleRules::turn_after() {
  const int32_t now = played(), out = blend_out(p.clip), from = turn_from(p.clip);
  int32_t to = turn_to(p.clip);
  const auto cancels = animation.info.cancels.of(p.clip);
  const int32_t last = cancels.empty() ? out : frame_of(cancels.back().frame), first = cancels.empty() ? out : frame_of(cancels.front().frame);
  const int32_t second = cancels.size() > 1 ? frame_of(cancels[1].frame) : out;
  const float angle_of_clip = turn_angle(p.clip, p.mirrored);
  if (angle_of_clip == 0.0f && to > out) {
    to = 0;
  } else if (!p.spins && now >= from && now <= (to + from) / 2) {   // the clip's turn is bent to where the ball will be
    const float ball = direction(p.position, ball_in(static_cast<int32_t>(rate() * 12.0f / 60.0f + 0.5f)));
    if (std::fabs(math::turn(angle_of_clip, turn_between(p.facing, ball))) < 22.5f) result.spin = BodyOrder::Spin{ball, static_cast<int32_t>(static_cast<float>(to - now) + 0.5f)};
  }
  const bool turned = now >= to;
  if (turned) steer_after_ball();
  const float side = std::fabs(side_of_steps()), ahead = last_kmh_ahead();
  const bool half_turn = std::fabs(w.turn) > 112.5f;
  const bool runs = (now >= second || ahead >= (half_turn ? 11.0f : 8.0f) || angle_of_clip == 0.0f) && side <= 67.5f;
  const float distance = level(w.ball, p.position), to_ball = std::fabs(turn_between(p.facing, direction(p.position, w.ball)));
  if (now > last || (((w.stops && distance < 1.0f) || (now > first && distance < 0.7f)) && to_ball < 90.0f)) {
    run_after();
    return enter(DribbleStep::running_after);
  }
  if (runs) {
    new_step(!turned);
    return;
  }
  if (last <= now || (order.manner != 2 && !order.chases && !w.stops && !w.next_26)) start_stepping(last > now);
}

float DribbleRules::running_pace(int32_t asked) const {
  const float ahead = ahead_kmh();
  if (asked == 0) {
    if (d.pace == 0) return 0.3f;
    if (d.pace == 1) return series_is(d.series, {3, 4, 8}) ? highest_pace() : series_is(d.series, {2, 7, 12}) ? 0.71f : 0.45f;
    return d.pace == 2 ? highest_pace() : 0.45f;
  }
  if (asked > 2) return 0.45f;
  if (d.pace != 2 && !series_is(d.series, {2, 3, 4, 7, 8, 12})) return ahead >= 16.0f ? 0.55f : ahead >= 8.0f ? 0.45f : 0.3f;
  if (ahead < 16.0f) return 0.55f;
  const float top = highest_pace(), skill = ability_share(static_cast<float>(s.abilities.dribbling));
  float held = (0.2f - skill * skill * 0.2f) + (0.8f - ramp_up(ahead, 16.0f, 26.0f) * 0.8f);
  if (s.abilities.style == 2) held = held * 0.95f;
  return top - held * (top - 0.6f);
}

void DribbleRules::run_after() {
  const int32_t now = played(), out = blend_out(p.clip), touches = static_cast<int32_t>(animation.info.touches.of(p.clip).size());
  const int32_t touch = touches > 0 ? touch_frame(p.clip, std::min(s.touch, touches - 1)) : 0;
  const auto cancels = animation.info.cancels.of(p.clip);
  int32_t leave = cancels.empty() ? 0 : frame_of(cancels.front().frame);
  if (leave < 1) leave = out;
  if (leave > 0 && leave <= touch) leave = touch + 1;
  bool mirrored = p.mirrored;
  float phase = 0;
  if (touch <= 0 || !animation.info.steps.of(p.clip).empty()) {
    const int32_t foot = last_foot();
    mirrored = foot == 2 || foot == 3;
    if (foot == 1 || foot == 3) phase = 0.25f;
  } else if (now < touch || (leave + frames(8) < out && now < leave + frames(4))) {
    mirrored = !p.mirrored;
  }
  d.play_speed = 1.0f;
  const bool running = step_is({7, 8});
  float pace = running ? s.pace : running_pace(d.pace);
  int32_t clip = pace > 0.75f ? 3133 : 3077;
  RunSet set = RunSet::normal;
  if (highest_pace() * 0.9f <= pace) {
    clip = 3133;
  } else {
    const Vec3 ball = ball_in(frames(10));
    const float distance = level(ball, p.position);
    if (pace <= 0.3f && distance > 0.5f) pace = 0.3f;
    if (order.chases && ramp_up(pace, 0.3f, 0.6f) * 1.5f + 1.5f > distance && s.around.height / 100.0f * 0.5f > ball.y && ball_kmh() < 16.0f) clip = 3145, set = RunSet::adjust;
  }
  if (opponent(1.5f, 112.5f, 180.0f) <= 21) set = RunSet::guard_back;
  if (running && p.memory.run_set == set) return;
  if (running) phase = phase + 2.0f / rate();
  end_spin();
  result.ends_glide = true, result.glide.reset();
  result.feet = {.lets_go = true};
  d.series = DribbleSeries::normal, d.spin_at = 0, d.new_facing = p.facing;
  float fade = d.pace == 2 ? 0.3f : 0.25f;
  const float across = std::fabs(math::turn(p.facing, p.body_facing));
  if (across > 45.0f) fade = fade + 0.1f;
  else if (across > 33.75f) fade = fade + 0.05f;
  if (d.step != DribbleStep::waiting_2) {
    bool quick = false;
    if (across < 45.0f && s.around.head.y > s.around.height / 100.0f - body() * 0.5f) {
      const Vec3 left = from_body(s.around.left_foot), right = from_body(s.around.right_foot);
      quick = (left.x < 0.35f && left.x > -0.1f && right.x < 0.1f && right.x > -0.35f && (left.y < 0.15f || right.y < 0.15f)) || set == RunSet::adjust;
    }
    if (quick) fade = d.pace == 2 ? 0.2f : 0.16666667f;
  }
  start({clip, mirrored, run_fade(fade), 1.0f, 0.0f, 0, set, phase});
  result.touch = 0;
  result.pace = pace;
  p.memory.run_set = set;
}

// The ball is too far ahead for a step: a clip in which he turns to it and runs up. `any_way` also takes it for balls beside him.
bool DribbleRules::catch_up(bool any_way) {
  const Vec3 ball = ball_in(1), seen = from_body(ball), later = ball_in(frames(30) + 1);
  float ahead = ahead_kmh();
  Vec3 there = p.position;
  go(there, p.facing, static_cast<float>(frames(14)) * level(last_step(), Vec3{}));
  const float distance = level(later, there);
  float side = math::turn(p.facing, direction(there, later)), wide = std::fabs(side);
  const float now_wide = std::fabs(math::turn(p.facing, direction(p.position, ball)));

  float least = 1.5f;
  if (wide < 11.25f) least = nearest_distance() > 7.0f && w.pace < 2 ? 3.5f : 1.75f;
  else if (wide > 135.0f) least = 0.5f;
  else if (wide > 56.25f) least = 0.8f;
  if (w.stops && w.looks == 0) least = least * 1.5f;
  const bool runs_already = p.clip == 711 || p.clip == 721;
  if ((distance > 2.5f || wide < 45.0f) && runs_already) return false;
  if (distance <= least || (ahead >= 25.0f && wide <= 22.5f)) return false;
  if (!any_way && !(wide < 11.25f && distance > 1.8f) && wide <= 112.5f) return false;
  if (highest_pace() * 0.9f <= s.pace && wide <= 22.5f) return false;
  if (level(ball, p.position) <= 0.4f && std::fabs(seen.x) <= 0.5f && seen.z >= -0.25f) return false;
  if (now_wide < 67.5f && wide > 135.0f) return false;

  if (wide >= 22.5f && wide < 45.0f) side = side < 0.0f ? -22.5f : 22.5f, wide = 22.5f;
  int32_t row = 1475;
  if (wide > 22.5f && ahead > 13.5f) {
    if (ahead < 22.0f) {
      if (wide < 67.5f) row = wide > 45.0f && distance < 2.0f ? 1475 : 1470;
      else row = (wide >= 157.5f && distance < 2.0f) || (wide >= 135.0f && distance < 1.0f) ? 1470 : 1487;
    } else if (wide >= 67.5f) {
      row = 1490;
    } else if (distance > 2.5f) {
      row = runs_already ? 1490 : 1477;
    } else {
      row = wide > 45.0f ? 1490 : 1470;
    }
  } else if (wide > 22.5f) {
    if (ahead < 2.5f) row = 1380;
    else if (wide <= 67.5f) row = ahead < 8.0f && distance < 2.0f ? 1459 : 1475;
    else if (wide > 90.0f && ahead < 11.0f && distance < 2.0f) row = 1380;
    else row = (wide >= 157.5f && distance < 2.0f) || p.clip == 642 || p.clip == 621 ? 1465 : 1468;
  }
  const int32_t column = nearest_column(row, side);
  const anim::Choice clip = choice(row, column);
  bool mirrored = clip.mirrored;
  float from = 0;                     // seconds into the clip: the foot and the stride he is in
  if (straight(column)) {
    const Vec3 left = from_body(s.around.left_foot), right = from_body(s.around.right_foot);
    const auto swings = [](const Vec3& behind, const Vec3& other) { return behind.y < 0.25f && behind.z < -0.27f && other.z > -0.1f; };
    const int32_t foot = last_foot();
    mirrored = foot == 2 ? swings(left, right) : foot == 0 ? !swings(right, left) : foot == 1;
    if (d.pace == 2) ahead = ahead + 2.0f;
    if (ahead > 22.0f) from = 1.175f, mirrored = !mirrored;
    else if (ahead > 19.0f) from = 0.75f, mirrored = !mirrored;
    else if (ahead > 14.0f) from = 0.5f;
    else if (ahead > 9.0f) from = 0.25f, mirrored = !mirrored;
  }
  float acceleration = static_cast<float>(s.abilities.acceleration);
  if (const int32_t energy = s.around.runner.short_energy; energy <= 10) acceleration = acceleration - (10.0f - static_cast<float>(energy));
  const float share = ability_share(acceleration, 99.0f), body = s.around.runner.body;
  const float small = body < 0.9166f ? 1.0f : body >= 1.0833f ? 0.0f : (body - 1.0833f) / -0.1667f;
  d.play_speed = (share * share * 0.1f + 0.95f) + small * 0.05f;
  float fade = straight(column) ? 0.2f : 0.13333334f;
  if (body_low(5)) fade = fade + 0.06666667f;
  const float across = std::fabs(math::turn(p.facing, p.body_facing));
  if (across > 45.0f) fade = fade + 0.15000001f;
  else if (across > 33.75f) fade = fade + 0.1f;
  start({clip.clip, mirrored, fade, d.play_speed, from});
  enter(DribbleStep::catching_up);
  return true;
}

void DribbleRules::catching_up() {
  const int32_t now = played(), out = blend_out(p.clip), from = turn_from(p.clip);
  int32_t to = turn_to(p.clip);
  const auto cancels = animation.info.cancels.of(p.clip);
  const int32_t first = cancels.empty() ? out : frame_of(cancels.front().frame), second = cancels.size() > 1 ? frame_of(cancels[1].frame) : out;
  const int32_t last = p.clip == 3012 && cancels.size() > 1 ? to - 1 : out;
  // Clips that he may leave for a run only after their second mark.
  const bool holds = one_of(p.clip, {2247, 2251, 2895, 3045, 3047, 3049, 3056, 3080, 3081, 3082, 3085, 3086, 3087, 3089, 3090, 3091});
  const float angle_of_clip = turn_angle(p.clip, p.mirrored);
  if (angle_of_clip == 0.0f && to > last) {
    to = 0;
  } else if (!p.spins && now >= from && now <= (to + from) / 2) {   // the clip's turn is bent to where the ball will be
    Vec3 there = p.position;
    go(there, p.facing, static_cast<float>(frames(12)) * level(last_step(), Vec3{}));
    const float way = direction(there, ball_in(frames(18))), side = math::turn(p.facing, way);
    if (std::fabs(math::turn(angle_of_clip, side)) < 50.625f) {
      const bool long_way = std::fabs(side) > 22.5f && (angle_of_clip < 0.0f) != (side < 0.0f);
      result.spin = BodyOrder::Spin{way, static_cast<int32_t>(static_cast<float>(to - now) + 0.5f), long_way};
    }
  }
  if ((w.looks == 1 || w.looks == 2) && stop_step(true)) return;
  if (s.around.match.phase == 1 && now >= to) {
    end_spin();
    steer_after_ball();
  }
  const float ahead = last_kmh_ahead();
  if (held_back()) return;
  const Vec3 ball = ball_in(frames(20) + 1), there = static_cast<float>(frames(12)) * last_step() + p.position;
  const float distance = level(there, ball), side = std::fabs(math::turn(p.facing, direction(there, ball)));
  bool runs = now >= last;
  if (!runs) {
    const bool near = (w.stops && w.looks == 0 && distance < 1.3f) || (now > first && distance < 1.0f);
    runs = near && !(holds && now <= second) && side < 90.0f;
  }
  if (!runs) {
    if (angle_of_clip == 0.0f || now >= first) new_step(true);
    return;
  }
  if (ahead > 22.0f) d.pace = 2;
  run_after();
  enter(DribbleStep::running_after);
}

// An opponent's hand at his belly makes his clip a little slower in every frame, and when that opponent runs along behind him he can stumble. Without a hand
// there the clip comes back to the speed his steps should have.
bool DribbleRules::held_back() {
  const int32_t by = opponent(1.5f, 0.0f, 135.0f);
  if (by > 21 || !(s.around.players[static_cast<size_t>(by)].hand_to_belly < 0.5f)) {
    if (d.play_speed <= s.clip_speed) return false;
    const float next = s.clip_speed * 1.005f;
    result.clip_speed = next > d.play_speed ? d.play_speed : std::max(0.7f, next);
    return false;
  }
  const float next = s.clip_speed * 0.995f;
  result.clip_speed = next > d.play_speed ? d.play_speed : std::max(0.8f, next);
  if (stumbles(p.clip)) return false;
  const MoveNeighbour& he = s.around.players[static_cast<size_t>(by)];
  const Vec3 ball = from_body(ball_in(1)), him = from_body(he.position);
  if (!(ball.z > 0.3f) || !(std::fabs(ball.x) < 0.5f)) return false;
  if (!(angle(p.facing, he.facing) < 90.0f) || !(he.kmh > 8.0f) || !(angle(p.facing, he.way) < 90.0f)) return false;
  if (!(angle(p.facing, direction(ball_in(1), ball_in(2))) < 67.5f) || !(him.z < -0.1f)) return false;
  start({last_kmh_ahead() < 11.0f ? 4377 : 4379, him.x < 0.0f, 0.15f, 1.0f, 0.0f});
  enter(DribbleStep::catching_up);
  return true;
}

void DribbleRules::running_after() {
  d.goal_way = math::wrapped_degrees(p.facing);
  const bool low = body_part(s.around.ball.point(0).position.y, body()) <= 9;
  if (w.stops && order.manner != 2 && !w.shields) return stop(false);
  if (!w.small_turns) new_step(false);
  else if (order.manner != 2 && !order.chases && !w.next_26) start_stepping(true);
  if (d.step != DribbleStep::running_after) return;
  d.play_speed = 1.0f;
  near_ball(low);
}

void DribbleRules::closing_in() {
  look_as_asked();
  d.goal_way = math::wrapped_degrees(p.facing);
  near_ball(false);
  // shortcut: when the dribble by the table has taken over, the original goes on here and may put a run over its clip (once in 3,000 made-up cases, never in a
  // recording); to be ported when a recording shows it.
  if (result.leaves_for || d.step == DribbleStep::waiting) return;
  if (takes_high_ball()) return;
  if (w.shields && !runs_too_fast_to_shield()) return void(go_over_to_table(false));
  if (take_on()) return;
  if ((!w.stops || w.looks == 3) && !order.chases && !w.next_26 && order.manner != 2) {
    if (w.small_turns) {
      start_stepping(false);
    } else {
      if (s.around.kmh <= 11.0f) d.pace = 0;
      new_step(false);
    }
  } else if ((w.looks == 1 || w.looks == 2) && (!w.shields || w.stops_at_first) && stop_step(false)) {
    return;
  }
  if (d.step == DribbleStep::closing_in) run_after();
}

void DribbleRules::near_ball(bool low) {
  static constexpr std::array<float, 3> kPaces = {0.3f, 0.55f, 0.71f};
  const float now = present_pace(), ball_speed = ball_kmh();
  const int32_t n = frames(10);
  const Vec3 way = normal(last_step());
  const float speed = per_frame(std::max(5.0f, now * 28.0f), rate()), steps = static_cast<float>(n);
  const float distance = level(ball_in(1), p.position);
  const float later = level({speed * way.x * steps + p.position.x, 0.0f, speed * way.z * steps + p.position.z}, ball_in(n + 1));
  steer_after_ball();
  float want = 0, next = 0;
  if (!step_is({1, 2, 11})) {
    d.pace = static_cast<int8_t>(std::clamp<int32_t>(d.pace, 0, 2));
    want = std::max(order.speed, kPaces[static_cast<size_t>(d.pace)]);
    if (d.pace == 1) want = 0.45f;
    if (later > 0.6f) want = 1.0f;
    if (w.shields) want = std::max(0.45f, std::max(0.55f, want));
    const float top = highest_pace();
    next = std::min(next_pace(s.around.runner, limited(want, 0.0f, 1.0f), now, match::highest_pace(s.around.runner), rate()), top);
  }
  float limit = low ? 0.054f : 0.54f;
  const auto take = [&] { change_pace(next), d.pace = static_cast<int8_t>(pace_class(next)); };
  if (body_part(w.ball.y, body()) > 5 || body_part(ball_in(0).y, body()) > 8) {
    limit = 1.17f;
  } else if (w.next_26) {
    if (want > now) take();
    return;
  }
  if (ball_is_close(distance, limit, ball_speed)) want = 0, d.pace = static_cast<int8_t>(pace_class(next));
  if (want > now) take();

  int32_t soon = static_cast<int32_t>(static_cast<float>(clip_frames(20) - clip_frames(0)) / d.play_speed + 0.5f);
  if (soon < 1) soon = clip_frames(20);
  const float kmh = s.around.kmh;
  if (ball_in(soon + 1).y <= ball_height() && ball_speed < 0.9f && (kmh > 11.0f || (kmh > 5.0f && later < 1.0f))) {
    d.look_at = math::turned({0.0f, 0.0f, 1.0f}, p.facing) + p.position;
    if (stop_step(true) || d.step == DribbleStep::stopping_ball) return;
  }
  if (ball_speed < 0.9f && limit >= distance && d.pace == 0 && (p.clip == 3077 || d.step == DribbleStep::closing_in)) {
    stand();
    enter(DribbleStep::waiting);
  }
}

// He reaches the ball without a step: he slows down to its speed.
bool DribbleRules::ball_is_close(float distance, float limit, float ball_speed) {
  float pace = present_pace();
  if (pace < 0.0f) pace = s.around.kmh >= 22.0f ? 0.71f : s.around.kmh >= 11.0f ? 0.55f : 0.3f;
  const int32_t n = frames(14);
  const float speed = std::min(25.0f, std::max(5.0f, pace * 28.0f)), step = per_frame(speed, rate()), count = static_cast<float>(n);
  const Vec3 mean = normal(s.around.recent_step), last = normal(last_step()), ball = ball_in(n + 1), now = ball_in(1);
  const Vec3 there{step * mean.x * count + p.position.x, step * mean.y * count + p.position.y, step * mean.z * count + p.position.z};
  const float by_mean = level(there, ball), by_last = level({step * last.x * count + p.position.x, 0.0f, step * last.z * count + p.position.z}, ball);
  const float then = std::fabs(math::turn(p.facing, direction(there, ball))), at_once = std::fabs(math::turn(p.facing, direction(p.position, now)));
  const float next = std::fabs(math::turn(p.facing, direction(p.position + step * mean, now)));
  const bool high = body_part(w.ball.y, body()) > 5 || body_part(ball_in(0).y, body()) > 8;
  float near = 0.7f, followed = ball_speed;
  bool straightens = true;
  if (order.manner == 2 || !w.stops_at_first || order.looks == 1 || order.looks == 2) {
    const Vec3 seen = from_body(w.ball);
    if (std::fabs(seen.x) < 0.3f) near = 0.4f;
    if (w.shields && distance >= 0.3f && seen.y <= 0.3f) near = 0.2f, straightens = false, followed = 16.0f;
  }
  const bool runs_away = speed * 1.2f < ball_speed && (distance >= 0.5f || speed < ball_speed);
  if (runs_away || (at_once >= 90.0f && !high) || (next <= 80.0f && then <= 80.0f && limit < distance && near < by_mean && near < by_last) || gliding()) return near + 0.05f > by_mean;

  if (series_is(d.series, {0, 9})) {
    float to = pace;
    const auto towards = [&](float goal) { return pace - 0.02f > goal ? pace - 0.02f : static_cast<double>(pace) + 0.02 < static_cast<double>(goal) ? pace + 0.02f : goal; };
    if (followed >= 28.0f) to = towards(0.71f);
    else if (followed >= 16.0f) to = towards(0.55f);
    else if (followed >= 11.0f) to = towards(0.3f);
    else if (pace > 0.15f) to = pace - ((pace <= 0.3f ? 0.0f : pace >= 0.71f ? 1.0f : (pace - 0.3f) / 0.40999997f) * 0.06f + 0.02f);
    else to = 0.15f;
    change_pace(to);
  }
  if (straightens && (by_mean < 0.275f || next > 80.0f || then > 80.0f)) {   // one plain step ahead
    const Vec3 ahead = math::turned({0.0f, 0.0f, per_frame(speed > 11.0f ? speed * 0.5f : 1.5f, rate())}, p.facing);
    result.glide = BodyOrder::Glide{.to = ahead + p.position, .frames = 1, .first = ahead, .last = ahead};
  }
  return true;
}

// He turns towards the ball, a little to the side of his foot, as far as his pace lets him in one frame.
void DribbleRules::steer_after_ball() {
  const int32_t now = played();
  int32_t may_leave = turn_to(p.clip);
  if (const auto cancels = animation.info.cancels.of(p.clip); !cancels.empty()) {
    may_leave = frame_of(cancels.back().frame);
    if (p.clip == 750) may_leave = (may_leave + blend_out(p.clip)) / 2;
  }
  const Vec3 soon = ball_in(clip_frames(14));
  bool active = false;
  if (step_is({1, 2})) {
    active = ball_kmh() > 2.0f || std::fabs(from_body(soon).x) > 0.2f;
  } else if (step_is({3, 4, 5, 6, 12, 20, 21})) {
    if (!p.spins && now >= may_leave) {
      const float side = turn_between(p.facing, direction(p.position, soon));
      const bool past = now >= turn_to(p.clip) || (now >= frames(40) && std::fabs(side) < 22.5f && !same_side(side, turn_angle(p.clip, p.mirrored))) ||
                        (straight(d.turn_class) && now > touch_frame(p.clip) + 1);
      active = past && (s.around.match.frame - s.around.match.touch_frame > frames(6) || s.around.match.touch_player == s.around.player);
    }
  } else {
    active = step_is({7, 8, 11, 13, 14, 15, 16, 17, 22});
  }
  if (!active) return;

  float off = s.abilities.left_footed ? -0.15f : 0.15f;
  const int32_t other = d.avoided ? opponent(3.0f, 22.5f, 168.75f) : opponent(2.0f, 45.0f, 157.5f);
  d.avoided = false;
  if (other <= 21) {   // the ball goes to the side away from him
    off = turn_between(p.facing, direction(p.position, s.around.players[static_cast<size_t>(other)].position)) >= 0.0f ? 0.2f : -0.2f;
    d.avoided = true;
  }
  if (w.shields) off = 0.0f, d.avoided = false;
  const Vec3 later = ball_in(clip_frames(static_cast<int32_t>(ramp_up(level(soon, p.position), 2.0f, 3.5f) * 30.0f + 14.0f)));
  const float to_ball = direction(p.position, later);
  const Vec3 target = later + math::turned({off, 0.0f, 0.0f}, to_ball);
  const float way = direction(p.position, target), side = turn_between(p.facing, way), wide = std::fabs(side);
  const bool waits = step_is({1, 2, 11});
  if (waits && wide <= 10.0f) return;
  if (wide > 90.0f && std::fabs(turn_between(math::direction_degrees(last_step()), to_ball)) > 90.0f) {
    if (level_squared(p.position, target) > 49.0f) result.leaves_for = 2;
    return;
  }
  const float kmh = s.around.kmh, whole = 450.0f / rate();
  const float most = waits ? whole * 0.25f : d.pace == 2 && kmh > 22.0f ? whole / 5.5f : d.pace >= 1 && kmh > 16.0f ? whole / 5.0f : d.pace >= 1 && kmh > 13.5f ? whole * 0.25f : whole / 3.0f;
  face(wide <= most ? way : math::wrapped_degrees(p.facing + (side >= 0.0f ? 1.0f : -1.0f) * most));
}

void DribbleRules::stop(bool stay) {
  if (d.looks == 3 || w.faces) look_as_asked();
  const Vec3 ball = s.around.match.ball_velocity;
  if ((w.looks == 1 || w.looks == 2) && length(ball) * 3.6f > 2.0f) {
    stop_step(stay);
    return;
  }
  if (stay || (!step_is({13, 22}) && catch_up(true))) return;
  const Vec3 step = s.around.ball.step(1, rate());
  if (kmh_from(std::sqrt(step.x * step.x + step.z * step.z), rate()) <= 1.0f && w.stops) {
    stand();
    return enter(DribbleStep::waiting);
  }
  if (d.step != DribbleStep::running_after) run_after();
  enter(DribbleStep::closing_in);
}

bool DribbleRules::go_over_to_table(bool also_slow) {
  if (!s.table) return false;
  TableSituation now = s.table->situation;
  now.asked_way = d.meant_way, now.way_before = d.way_before_step, now.glide_extra = glide_extra();
  const TableBegin how{.stops = w.stops, .stops_at_first = w.stops_at_first, .look_at = w.look_at, .way = w.way, .also_slow = also_slow};
  const std::optional<DribbleResult> begun = begin_table_dribble(s.table->order, how, s.table->memory, d, p, now);
  if (!begun) return false;
  enter(DribbleStep::entering);   // the original keeps the step of every action in one place
  result.missing = result.missing || begun->missing;
  result.leaves_for = kTableDribble;
  return true;
}

bool DribbleRules::runs_too_fast_to_shield() const {
  const MoveNeighbour& me = s.around.players[static_cast<size_t>(s.around.player)];
  const float turn = std::fabs(w.turn), limit = std::fabs(turn_between(me.facing, s.around.to_line)) >= 130.0f ? 23.2f : 19.0f;
  return w.shields && me.kmh >= limit && turn >= 30.0f && turn <= 150.0f;
}

// A step that ends facing the point he looks at. True: another action took its place.
// shortcut: when that is a trap, the original says no here, and most rules that asked then put a run over the trap's clip, which leaves the trap in a step meant for
// other traps (0x140796FF0). Seen once in 1,000 made-up cases, never in a recording; to be ported with those traps.
bool DribbleRules::stop_step(bool only_try) {
  if (takes_high_ball()) return true;
  const auto run_up = [&] {
    if (!step_is({7, 13, 22})) run_after();
    enter(DribbleStep::closing_in);
  };
  if (w.stops && s.table) {   // who means to stop does it by the table, or runs up to the ball
    if (go_over_to_table(true)) return true;
    if (only_try) return false;
    if (d.step == DribbleStep::closing_in) near_ball(true);
    else run_up();
    return false;
  }
  const float to = direction(p.position, w.look_at), turn = turn_between(w.from, to), wide = std::fabs(turn);
  int32_t column = turn_class(turn);
  const auto swap = [&](std::initializer_list<std::pair<int32_t, int32_t>> list) {
    for (const auto& [from, into] : list)
      if (column == from) return void(column = into);
  };
  if (wide > 115.0f && wide <= 135.0f) swap({{3, 2}, {14, 15}});
  else if (wide > 70.0f && wide <= 90.0f) swap({{5, 4}, {12, 13}});
  else if (wide > 25.0f && wide <= 45.0f) swap({{7, 6}, {10, 11}});
  const float speed = play_speed(s.abilities.acceleration, w.pace), ahead = ahead_kmh();
  int32_t pace = d.pace;
  if (pace == 0) pace = ahead > 22.0f ? 2 : ahead > 16.0f ? 1 : 0;
  else if (pace == 2) pace = ahead < 13.5f ? 0 : ahead < 22.0f ? 1 : 2;
  else pace = ahead > 22.0f ? 2 : ahead < 13.5f ? 0 : pace;
  const bool swapped = swapped_for(column, ball_in(10), Foot::free);
  const anim::Choice clip = choice((pace == 2 ? 911 : 889) - swapped, column);
  const float skill = ability_share(static_cast<float>(s.abilities.dribbling));
  const int32_t first = std::min(static_cast<int32_t>(skill * skill * 5.0f), 4);
  for (int32_t start_at = first; start_at >= 0 && start_at > first - 3; --start_at) {
    Plan plan{.clip = clip.clip, .start = clip_frames(start_at), .frames = frames_to_touch(speed, start_at, clip.clip), .play_speed = speed, .mirrored = clip.mirrored};
    plan.ball = ball_in(plan.frames + 1);
    plan.way = way_of_step(clip.clip, clip.mirrored, column, turn, w.from, true);
    if (judge(plan, DribbleSeries::halt, column, pace, false) != 0) continue;
    d.series = DribbleSeries::halt;
    d.play_speed = speed;
    begin(plan, to, column, turn, w.from, pace, true, swapped);
    d.asked_way = math::wrapped_degrees(to);
    d.pace = static_cast<int8_t>(pace);
    enter(DribbleStep::stopping_ball);
    return false;
  }
  if (only_try) return false;
  if (d.step == DribbleStep::closing_in) {
    near_ball(true);
    return false;
  }
  run_up();
  return false;
}

}  // namespace pes::match
