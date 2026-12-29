// The steps with the ball: when the present one is left, what follows it, and where in its clip the next one has to begin to meet the ball.
#include <algorithm>
#include <cmath>

#include "match/player_dribble_rules.h"
#include "match/player_table_dribble.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_up;

namespace {
bool blocked(int32_t reason) { return one_of(reason, {1, 4, 10}); }   // he would have to be faster
}  // namespace

// The next step after this one.
bool DribbleRules::new_step(bool stay, bool enters) {
  const float played_at = d.play_speed;
  const float speed = one_of(w.turn_class, {7, 8, 9, 10}) && d.pace == 2 && w.pace == 2 ? play_speed(s.abilities.speed, 2) : play_speed(s.abilities.acceleration, w.pace);
  d.play_speed = speed;
  if (takes_high_ball()) return false;
  const bool too_fast = runs_too_fast_to_shield();
  if (w.shields && !too_fast && (go_over_to_table(false) || !s.table)) return false;
  const auto runs = [&] {
    if (stay) return;
    run_after();
    if (d.step != DribbleStep::running_after) enter(DribbleStep::running_after);
  };
  if (w.stops && order.manner != 2 && !w.shields) {
    d.play_speed = played_at;
    stop(stay);
    return false;
  }
  if (order.manner == 2 || !reachable() || order.chases) {
    if (!stay && !step_is({13, 22}) && catch_up(enters)) return false;
    d.play_speed = played_at;
    runs();
    return false;
  }

  if (s.constants.steps_close && opponent_at_side()) {
    d.play_speed = played_at;   // also when it then takes another step, whose clip is chosen for the new speed but played at this one
    if (step_close()) return true;
  }
  if (s.constants.always_steps_close && (step_close() || stay)) return false;
  if (!too_fast) {   // looking elsewhere than where he goes he takes the steps of the table
    const bool looks_elsewhere = s.table && s.table->order.move.look_elsewhere;
    if (looks_elsewhere ? w.pace != 2 && ball_in(1).y <= 0.5f && go_over_to_table(false) : step_across()) return !looks_elsewhere;
  }

  int32_t column = w.turn_class;
  float turn = w.turn;
  ClipSet set = next_set(w.pace, turn, false, {});
  if (choice(set.row, column).clip < 0) {
    turn = cut_turn(turn), column = turn_class(turn);
    set = next_set(w.pace, turn, false, {});
  }
  const anim::Choice clip = choice(set.row, column);

  // Where in the clip it begins.
  const float skill = ability_share(static_cast<float>(s.abilities.dribbling));
  int32_t start = std::min(static_cast<int32_t>(skill * skill * 3.0f), 2);
  bool looks_for_start = true;
  if (column == 7 || column == 10) {
    start += 2;
  } else if (straight(column)) {
    const auto runs_after_it = [&] {   // the ball rolls away from him in the direction he runs
      return w.pace != 2 && std::fabs(turn) < 3.0f && ball_kmh() > 22.0f &&
             std::fabs(turn_between(math::direction_degrees(last_step()), direction(ball_in(1), ball_in(2)))) < 5.625f && level(ball_in(frames(20) + 1), p.position) > 2.5f;
    };
    if (runs_after_it()) {
      looks_for_start = false;
      start = 6;
    } else if (d.step == DribbleStep::received_moving) {
      start = 6;
    } else {
      const Vec3 left = from_body(s.around.left_foot), right = from_body(s.around.right_foot);
      const int32_t foot = last_foot();
      bool late = false, decided = false;   // the other foot is on its way forwards
      if (!set.swapped) {
        if (foot == 0) start = 11, decided = true;
        else if (foot == 1) late = left.z + 10.0f > right.z && left.y < 0.2f;
        else start = foot == 2 ? 0 : 7, decided = true;
      } else {
        if (foot == 2) start = 11, decided = true;
        else if (foot == 3) late = right.z + 10.0f > left.z && right.y < 0.2f;
        else start = foot == 0 ? 0 : 7, decided = true;
      }
      if (!decided) start = late && s.action_frames >= frames(4) && s.around.match.frame - s.around.match.touch_frame >= frames(16) ? 16 : 0;
    }
  }
  start = std::clamp(start, 0, frames(20));

  Plan plan{.clip = clip.clip, .start = start, .play_speed = speed, .mirrored = clip.mirrored};
  plan.frames = frames_to_touch(d.play_speed, start, clip.clip);
  plan.ball = ball_in(plan.frames + 1);
  plan.way = way_of_step(clip.clip, clip.mirrored, column, turn, w.from, false);
  w.turn = turn, w.turn_class = column;
  bool begins = false;
  // Who shields the ball does it by the table or not at all. shortcut: a command of the computer to shield counts as well in the original, add it with slice D.
  if (!(s.table && !too_fast && w.shields) && looks_for_start) {
    if (const int32_t reason = judge(plan, set.series, column, w.pace, false); reason == 0) {
      plan.start = clip_frames(start);
      begin_step(set, plan);
      begins = true;
    } else if (other_start(set, reason, start, plan)) {
      return true;
    }
  }
  if (!begins && !step_is({13, 22}) && !stay && catch_up(enters)) return false;
  if (!begins && !step_is({7, 13, 22}) && !stay) {
    if (d.step != DribbleStep::closing_in) run_after();
    enter(DribbleStep::running_after);
  }
  if (d.step == DribbleStep::running_after) d.play_speed = 1.0f;
  else if (!begins) d.play_speed = played_at;
  return begins;
}

void DribbleRules::begin_step(const ClipSet& set, const Plan& plan) {
  d.series = set.series;
  begin(plan, w.way, w.turn_class, w.turn, w.from, w.pace == 0 ? straight(w.turn_class) : w.pace, false, set.swapped);
  enter(series_is(set.series, {0, 9}) ? DribbleStep::stepping : DribbleStep::faster_step);
}

// The first choice does not meet the ball: later or earlier starts and other clips, in the original's order.
bool DribbleRules::other_start(const ClipSet& first, int32_t reason, int32_t start, Plan& plan) {
  ClipSet set = first;
  const int32_t column = w.turn_class;
  const float turn = w.turn;
  anim::Choice clip = choice(set.row, column);
  Plan trial{.play_speed = d.play_speed};
  const auto way_with = [&](anim::Choice c) { return w.from + (straight(column) ? turn : rest_of_turn(c.clip, c.mirrored, turn, false)); };
  float way = way_with(clip);
  int32_t last = 0;                      // frames of the try before: the same ones are not judged again
  enum class Outcome { reaches, fails, too_short, same };
  int32_t why = 0;
  const auto attempt = [&](anim::Choice c, int32_t from, float least, DribbleSeries series) {
    const int32_t n = frames_to_touch(d.play_speed, from, c.clip);
    if (n == last) return Outcome::same;
    if (n < frames(least)) return Outcome::too_short;
    last = n;
    trial.clip = c.clip, trial.mirrored = c.mirrored, trial.start = from, trial.frames = n;
    trial.ball = ball_in(n + 1), trial.way = way;
    why = judge(trial, series, column, w.pace, false);
    return why == 0 ? Outcome::reaches : Outcome::fails;
  };
  const auto take = [&](bool moves_ball) {
    if (moves_ball) w.ball = trial.ball;
    plan = trial;
    plan.start = clip_frames(trial.start);
    begin_step(set, plan);
    return true;
  };

  if (one_of(reason, {3, 5, 6, 8, 11, 12})) {   // he would be too late or to the side: other clips can help
    for (int32_t i = start + 1; i < start + 4 && i < 20; ++i) {
      const Outcome o = attempt(clip, i, 10.0f, set.series);
      if (o == Outcome::reaches) return take(false);
      if (o == Outcome::too_short) break;
    }
    if (series_is(set.series, {0, 9})) {
      const int32_t row = touching_row(w.pace, set.swapped, set.series == DribbleSeries::short_touches, column, turn);
      if (const anim::Choice c = choice(row, column); c.clip >= 0) {
        way = way_with(c), last = 0;
        for (int32_t i = 4; i <= 14; ++i) {
          const Outcome o = attempt(c, i, 8.0f, set.series);
          if (o == Outcome::reaches) return set.row = row, set.series = DribbleSeries::normal, take(true);
          if (o == Outcome::too_short || (o == Outcome::fails && blocked(why))) break;
        }
      }
    }
    if (reason != 3) {
      last = 0;
      for (int32_t i = start + 4; i < 20 && i - start < 14; ++i) {
        const Outcome o = attempt(clip, i, 10.0f, set.series);
        if (o == Outcome::reaches) return take(false);
        if (o == Outcome::too_short) break;
      }
    }
    if (set.series == DribbleSeries::normal && straight(column)) {   // a long stride to a ball far ahead
      const int32_t row = w.pace == 2 ? 905 : 879;
      const anim::Choice c{choice(row, column).clip, set.swapped};
      const Vec3 meets = ball_from_start(animation, c.clip, c.mirrored, 0, body());
      if (std::sqrt(meets.x * meets.x + meets.z * meets.z) * 0.85f > level(ball_in(frames(20) + 1), p.position)) {
        way = way_with(c), last = 0;
        for (int32_t i = 0; i <= 14; ++i) {
          const Outcome o = attempt(c, i, 6.0f, set.series);
          if (o == Outcome::reaches) return set.row = row, set.series = DribbleSeries::normal, take(true);
          if (o == Outcome::too_short || (o == Outcome::fails && blocked(why))) break;
        }
      }
    }
    if (set.series == DribbleSeries::speeding_up_2) {
      const int32_t row = speeding_row(0, set.swapped, column, turn, false, false), most = straight(column) ? 5 : 4;
      const anim::Choice c = choice(row, column);
      way = way_with(c), last = 0;
      for (int32_t i = start + 1; i < 20 && i - start < most; ++i) {
        const Outcome o = attempt(c, i, 8.0f, DribbleSeries::speeding_up);
        if (o == Outcome::reaches) return set.row = row, set.series = DribbleSeries::speeding_up, take(true);
        if (o == Outcome::too_short) break;
      }
    }
    if (!one_of(reason, {3, 8})) {
      int32_t row;
      DribbleSeries series = set.series;
      if (d.pace == 2) {
        row = touching_row(1, set.swapped, straight(column) ? 0 : 1, column, turn);
      } else {
        const Vec3 ball = ball_in(static_cast<int32_t>(static_cast<float>(20 - clip_frames(6)) / d.play_speed + 0.5f) + 1);
        row = starting_row(w.pace, set.swapped, turn, ball, w.long_touch);
        series = set.series = w.pace == 2 ? DribbleSeries::start_fast : DribbleSeries::start;
      }
      if (const anim::Choice c = choice(row, column); c.clip >= 0) {
        way = way_with(c), last = 0;
        for (int32_t i = 6; i < 14; i += 2) {
          const Outcome o = attempt(c, i, 8.0f, series);
          if (o == Outcome::reaches) return set.row = row, set.series = series, take(true);
          if (o == Outcome::too_short) break;
        }
      }
    }
  }
  if (!one_of(reason, {1, 3, 4, 8, 10})) return false;

  const bool far = in_the_way(frames(12), column, turn, w.pace);
  if (!far) {
    const int32_t limit = straight(column) && w.pace > d.pace && w.pace == 2 ? 12 : 3;
    last = 0;
    int32_t tries = 1;
    for (int32_t i = start - 1; i >= 0 && i <= 19; --i) {
      if (straight(column) && w.pace == d.pace && i < start - 2) break;
      const Outcome o = attempt(clip, i, 6.0f, set.series);
      if (o == Outcome::reaches) return take(false);
      if (o == Outcome::fails && why != 8 && tries > limit) break;
      if (++tries >= 12) break;
    }
    return false;
  }
  if (!series_is(set.series, {0, 4, 8})) return false;
  const int32_t row = touching_row(series_is(set.series, {4, 8}) ? d.pace : w.pace, set.swapped, 2, column, turn);
  const anim::Choice c = choice(row, column);
  if (c.clip < 0) return false;
  way = way_with(c), last = 0;
  const auto twice = [&] { return set.row = row, set.series = DribbleSeries::short_touches, take(true); };
  for (int32_t i = 4; i <= 10; ++i) {
    const Outcome o = attempt(c, i, 6.0f, DribbleSeries::short_touches);
    if (o == Outcome::reaches) return twice();
    if (o == Outcome::too_short) return false;
    if (o == Outcome::same || !blocked(why)) continue;
    last = 0;
    for (int32_t j = 3; j >= 0; --j) {
      const Outcome earlier = attempt(c, j, 6.0f, DribbleSeries::short_touches);
      if (earlier == Outcome::reaches) return twice();
      if (earlier == Outcome::too_short || (earlier == Outcome::fails && one_of(why, {6, 12}))) return false;
    }
    return false;
  }
  return false;
}

bool DribbleRules::reachable() const {
  return std::fabs(turn_between(p.facing, direction(p.position, ball_in(0)))) < 112.5f && level_squared(w.ball, p.position) <= 25.0f;
}

// The ball cannot be left alone for so long: it leaves the pitch, bounces, or an opponent would be at it.
bool DribbleRules::in_the_way(int32_t n, int32_t column, float turn, int32_t pace) const {
  if (order.chases) return false;
  const Vec3 ball = ball_in(n), later = ball_in(n + frames(12));
  if (std::fabs(later.x) > s.around.match.pitch.goal.line || std::fabs(later.z) > s.around.match.pitch.half_width) return true;
  const float rise = std::fabs(kmh_from(s.around.ball.step(0, rate()).y, rate()));
  if ((angle(p.facing, ball_way()) >= 45.0f || ball_kmh() <= 25.0f) && ((ball.y > 0.3f && rise > 4.0f) || rise > 9.0f)) return true;
  float near = s.abilities.style == 2 ? 2.1f : 2.0f;
  for (const MoveOpponent& o : s.around.opponents) {
    if (o.player > 21) continue;
    if (o.distance_squared > 100.0f) return false;
    const MoveNeighbour& him = s.around.players[static_cast<size_t>(o.player)];
    if (one_of(him.action, {16, 17}) || angle(p.facing, o.way) > 90.0f) continue;   // on the ground (probable)
    const Vec3 his = plus(him.position, static_cast<float>(n), him.expected_step(rate()));
    const float distance = level(his, ball), side = std::fabs(turn_between(p.facing + turn, direction(ball, his)));
    if (him.action >= 11 && him.action <= 13) near = near + 0.25f;
    if ((!straight(column) || (std::fabs(turn) > 11.25f && pace == 2) || (side > 45.0f && side < 135.0f && distance <= 1.0f)) && near >= distance) return true;
  }
  return false;
}

bool DribbleRules::wants_new_step() const {
  if (order.manner == 1) return false;
  const bool plain = !series_is(d.series, {3, 4, 5, 8, 10});
  if (straight(d.turn_class) && std::fabs(w.turn) > 28.0f && plain) return true;
  if (d.turn_class >= 7 && d.turn_class <= 10 && ((order.manner == 2 && plain) || w.stops)) return true;
  return (std::fabs(turn_between(d.asked_way, w.asked_way)) > 22.5f && !series_is(d.series, {5, 10})) || w.shields;
}

// From which frame on the present step may be left.
int32_t DribbleRules::earliest_leave() const {
  const auto cancels = animation.info.cancels.of(p.clip);
  const int32_t out = blend_out(p.clip), touch = touch_frame(p.clip, s.touch);
  int32_t leave = cancels.empty() ? out : frame_of(cancels.back().frame);
  if (touch >= leave) ++leave;
  if (d.series == DribbleSeries::halt) return leave;
  float least = 0.5f;   // at least so much of a second
  if (one_of(p.clip, {634, 610})) least = 0.45f;
  else if (one_of(p.clip, {550, 587, 544, 548, 641})) least = 0.425f;
  else if (one_of(p.clip, {832, 831, 844, 828})) least = 0.75f;
  if (one_of(p.clip, {622, 618})) leave = static_cast<int32_t>(rate() * (leave > 0 && same_side(turn_angle(p.clip, p.mirrored), turn_between(p.facing, w.asked_way)) ? 0.45f : 0.5f));
  else if (leave > 0 && static_cast<float>(leave) < rate() * least) leave = static_cast<int32_t>(rate() * least);
  if (p.clip == 550 && order.next != 151) leave = out;
  return leave;
}

void DribbleRules::stepping() {
  const int32_t now = played(), touch = touch_frame(p.clip, s.touch), out = blend_out(p.clip), from = turn_from(p.clip);
  const auto cancels = animation.info.cancels.of(p.clip);
  const float angle_of_clip = turn_angle(p.clip, p.mirrored);
  int32_t leave = earliest_leave(), to = turn_to(p.clip);
  if (angle_of_clip == 0.0f && to > out) to = leave;
  if (cancels.size() < 2 && straight(d.turn_class)) {
    if (angle(d.goal_way, w.asked_way) < 11.25f && d.next_pace == w.pace) leave += frames(6);
    else if (!cancels.empty()) leave = frame_of(cancels.front().frame);
  }
  if (leave > 0 && leave <= touch) leave = one_of(p.clip, {532, 600}) ? touch : touch + 1;
  steer_after_ball();
  if (w.shields && !runs_too_fast_to_shield() && (now < last_change(d.pace, d.turn_class) || now >= leave) && (go_over_to_table(false) || !s.table)) return;
  if (w.stops && !w.faces && w.looks != 0 && w.looks != 3) look_as_asked();
  if (order.long_touch && !w.stops) return missing();
  if (order.manner != 2 && now <= touch && d.series != DribbleSeries::series_17 && change_step()) return;
  if (result.missing) return;
  if (const anim::Touch meets = animation.info.touches.at(p.clip, static_cast<size_t>(s.touch)); meets.reach_to != 0 && now >= reach_from(meets) && reach_from(meets) > 0 && touch > reach_from(meets) + frames(2))
    result.feet.starts.emplace();

  turn_with_clip(touch, from, to, angle_of_clip);
  if (passes(touch) && s.touch_counts) d.pace = d.next_pace, touch_ball();
  leave = std::min(leave, out);
  const float distance = level(ball_in(1), p.position), ball_speed = ball_kmh();
  const bool free = !w.stops || order.manner != 2;
  bool next = false, urgent = false;
  const bool shields_on = w.shields && !runs_too_fast_to_shield() && angle(d.goal_way, w.asked_way) <= 22.5f;   // he keeps to the step he shields the ball with
  if (now >= leave && leave > 0 && free && !shields_on && (d.step != DribbleStep::stopping_ball || !w.stops)) {
    if (!order.chases) next = true;
    else if (d.pace < 2 && ball_speed > s.around.kmh && ball_speed > 16.0f && distance > 0.7f) urgent = next = true;
  }
  if (angle_of_clip != 0.0f && now < to && d.step != DribbleStep::stopping_ball && angle(d.goal_way, w.asked_way) < 22.5f && (w.pace != 2 || d.pace == 2) && !one_of(p.clip, {550, 587, 544, 548})) next = false;

  if (now >= leave && !(p.clip >= 741 && p.clip <= 749) && !(p.clip >= 4023 && p.clip <= 4026) && held_back()) return;
  const bool anew = wants_new_step();
  if (now >= out) {
    if (d.step == DribbleStep::stopping_ball || d.series == DribbleSeries::halt_and_face) d.looks = 3;
    if (d.touched == 0) d.touched = 2;
    if (d.step == DribbleStep::stopping_ball) {
      stand();
      enter(DribbleStep::waiting);
    } else {
      new_step(false);
      change_pace(running_pace(w.pace));
    }
    return;
  }
  const float along = last_kmh_ahead(), side = std::fabs(side_of_steps());
  if (!next) {
    if (now < leave || !free || d.step == DribbleStep::stopping_ball || d.step == DribbleStep::turning_to_point) return exchange_clip(touch);
    if (d.touched == 0) d.touched = 2;
    if (anew) {
      if (along < 8.0f || side > 67.5f) {
        d.looks = 3;
        return wait(true);
      }
    } else if (!straight(d.turn_class) || straight(w.turn_class) || d.pace == 2 || series_is(d.series, {2, 3, 4, 8, 12})) {
      return;
    }
    new_step(true);
    return;
  }
  if ((settled(d.series) || (along >= 4.0f && side <= 67.5f)) && (!one_of(p.clip, {550, 587, 544, 548}) || now >= to) && !w.small_turns) {
    if (d.series == DribbleSeries::halt_and_face) d.looks = 3;
    const bool speeds = (d.pace == 0 || d.pace == 1) && w.pace == 2;
    const float off = std::fabs(turn_between(p.facing, ball_way()));
    bool fresh = off <= 22.5f && speeds && !series_is(d.series, {2, 3, 4, 7, 8, 12});
    if (!fresh) {
      if (s.around.kmh <= ball_speed || distance >= 0.6f || off >= 22.5f) {
        const Vec3 step = last_step();
        Vec3 me = p.position;
        go(me, p.facing, static_cast<float>(frames(14)) * std::sqrt(step.x * step.x + step.y * step.y + step.z * step.z));
        fresh = (w.shields || order.chases) && level(ball_in(frames(30) + 1), me) > 1.75f;
      } else {
        fresh = true;
      }
    }
    new_step(!(fresh || urgent));
    change_pace(running_pace(w.pace));
    return;
  }
  d.looks = 3;
  if (angle_of_clip != 0.0f && d.step != DribbleStep::stopping_ball && std::fabs(turn_between(d.goal_way, direction(ball_in(1), ball_in(2)))) < 45.0f) wait(true);
  else wait(w.small_turns && d.step == DribbleStep::first_step);
}

// The body turns with the step: into the way after it, or on the part of the clip that turns, a little towards the ball.
void DribbleRules::turn_with_clip(int32_t touch, int32_t from, int32_t to, float angle_of_clip) {
  if (d.bend_from != d.bend_to) return missing();
  if (d.spin_at >= 0 && touch > d.spin_at && passes(d.spin_at + 1)) {
    result.spin = BodyOrder::Spin{d.new_facing, static_cast<int32_t>(static_cast<float>(touch - d.spin_at - 1) / s.clip_speed + 0.5f) + 1};
    return;
  }
  const float wide = std::fabs(angle_of_clip);
  if (from < 0 || touch >= from || !passes(from) || wide >= 90.0f) return;
  const MoveNeighbour& me = s.around.players[static_cast<size_t>(s.around.player)];
  const Vec3 mine = plus(me.position, static_cast<float>(frames(4) + 1), me.step);
  const float most = ramp_up(wide, 11.25f, 67.5f) * 11.25f + 11.25f;
  const float way = turned_towards(p.facing + angle_of_clip, direction(mine, ball_in(frames(20) + 1)), most);
  result.spin = BodyOrder::Spin{way, static_cast<int32_t>(static_cast<float>(to - from) / s.clip_speed + 0.5f) + 1};
}

bool DribbleView::touch_meets() const {
  const MoveMatch& match = s.around.match;
  const bool of_another = match.touch_player != s.around.player || match.touch_kind == 13;
  return !(of_another && match.frame - match.touch_frame <= frames(10)) && !one_of(p.clip, {532, 600});
}

void DribbleRules::touch_ball() {
  result.touches = true;
  result.meets = touch_meets();
  const int32_t touches = static_cast<int32_t>(animation.info.touches.of(p.clip).size());
  if (touches > 1 && s.touch != touches - 1) {
    kick_to_second_touch();
    result.touch = s.touch + 1;
    d.pace = 0;
    return;
  }
  if (step_is({9, 18})) return kick_to_stop();
  const bool back = d.turn_class < 3 || d.turn_class > 14;
  if (series_is(d.series, {0, 3, 4, 8})) {
    if (back && (d.pace == 1 || d.pace == 2)) --d.pace;
  } else if (series_is(d.series, {2, 7, 12})) {
    d.pace = !back;
  }
  kick_ahead();
}

// The same step at another pace: its clip goes on as another one from the same time on.
void DribbleRules::exchange_clip(int32_t touch) {
  const int32_t now = played();
  if (one_of(p.clip, {532, 600, 3410, 3452, 812, 750}) || series_is(d.series, {1, 2, 3, 4, 8, 12, 13, 14, 16, 17})) return;
  if (now <= touch || d.pace == w.pace || w.pace == 0 || d.turn_class < 5 || d.turn_class > 12) return;
  if ((std::fabs(turn_between(p.facing, ball_way())) >= 33.75f || std::fabs(turn_between(d.goal_way, ball_way())) >= 22.5f) && d.pace <= w.pace) return;
  const float distance = level(ball_in(frames(16) + 1), p.position);
  if (!(d.pace >= w.pace && distance < 2.0f)) {
    if (d.pace > w.pace || distance <= 1.75f) return;
  }
  const float angle_of_clip = turn_angle(p.clip, p.mirrored);
  int32_t row = running_row(w.pace, p.mirrored, d.turn_class, angle_of_clip, true);
  if (d.pace < w.pace) row = speeding_row(d.pace, p.mirrored, d.turn_class, angle_of_clip, false, false);
  int32_t clip = choice(row, d.turn_class).clip;
  if (p.clip == 641 && clip == 683) clip = 678;
  const auto outside = [&](int32_t from, int32_t to) { return from > now || to <= now; };
  float start_at = static_cast<float>(now + 1) / rate();
  if (turn_angle(clip, p.mirrored) == 0.0f || (outside(turn_from(p.clip), turn_to(p.clip)) && outside(turn_from(clip), turn_to(clip)))) {
    if (p.clip == clip) return;
  } else {
    if (p.clip != 641 || !one_of(clip, {683, 678})) return;
    const float off = turn_between(p.facing, ball_way());
    if ((off < 0.0f && p.mirrored) || (off > 0.0f && !p.mirrored) || std::fabs(off) <= 11.25f) return;
    if (clip == 683) start_at = static_cast<float>(now + frames(5)) / rate();
  }
  d.pace = static_cast<int8_t>(w.pace);
  start({clip, p.mirrored, 0.13333334f, s.clip_speed, start_at});
}

bool DribbleRules::may_change(int32_t last, int32_t column, int32_t pace) const {
  const int32_t now = played(), was = d.turn_class;
  const float t = static_cast<float>(now) / rate();
  const bool speeding = series_is(d.series, {3, 4});
  bool may = step_is({3, 4, 5, 6, 20, 21});
  if (d.step == DribbleStep::changed_step && (d.next_pace != 1 || pace != 0) && (d.next_pace != 2 || pace != 1) && speeding) may = true;
  if (!w.stops && w.faces && !straight(column) && was >= 6 && was <= 11) may = true;
  const bool across = (was <= 2 && column >= 15) || (was >= 15 && column <= 2), turns = !w.stops || w.faces;
  bool allowed = false;
  if (now <= last && was != column && angle(w.asked_way, d.goal_way) > (straight(was) ? 16.875f : 22.5f) && turns && !across && may && was != 4 && was != 13) allowed = !series_is(d.series, {7, 8});

  const auto beside = [&](int32_t to, std::initializer_list<int32_t> from) { return column == to && one_of(was, from); };
  const bool nearly = (column >= 7 && column <= 10 && straight(was)) ||
                      ((t < 0.15f || (t > 0.27f && t < 0.31f)) && (column == was || beside(5, {4, 6}) || beside(4, {5}) || beside(12, {11, 13}) || beside(13, {12}))) ||
                      (t < 0.15f && (beside(6, {5}) || beside(4, {6}) || beside(11, {12}) || beside(13, {11})));
  if (nearly) {
    if (pace == 2 && turns && !across && !(d.pace > 1 && d.next_pace != 1) && series_is(d.series, {0, 1, 11}) && column >= 4 && column <= 13) allowed = true;
    if (now < last && pace == 1 && turns && !across && (d.next_pace == 2 || speeding) && may && series_is(d.series, {0, 3, 4, 8, 9})) allowed = true;
  }
  if (now > last) return allowed;
  int32_t early = turn_from(p.clip);
  if (early <= 0) {
    int32_t first = static_cast<int32_t>(static_cast<float>(clip_frames(20) - clip_frames(0)) + 0.5f);
    if (first < 1) first = clip_frames(20);
    early = std::max(first - frames(4), 0);
  }
  if (w.stops && w.looks != 0 && w.looks != 3 && !w.faces && d.series != DribbleSeries::halt && (d.series != DribbleSeries::halt_and_face || now < early) && !series_is(d.series, {1, 2, 6, 7, 11, 12})) allowed = true;
  return w.shields || allowed;
}

// Another start of the same clip: up to one frame earlier for the clips that keep a steady speed, then later ones.
bool DribbleRules::find_other_start(Plan& plan, DribbleSeries series, int32_t column, int32_t pace, int32_t reason) const {
  if (!one_of(reason, {1, 3, 4, 5, 6, 8, 10, 11, 12})) return false;
  const int32_t touch = touch_frame(plan.clip), first = plan.start;
  int32_t low = first;
  if (series_is(series, {2, 3, 4, 5, 7, 8, 12}) && d.series != series) --low;
  if (low <= first) low = std::max(low, 1);
  else low = first;
  Plan trial = plan;
  trial.steady = false, trial.kmh = 0, trial.play_speed = d.play_speed;
  int32_t last = 0;
  const auto reaches = [&](int32_t start) {
    const int32_t n = static_cast<int32_t>(static_cast<float>(touch - start) / d.play_speed + 0.5f);
    if (n == last) return false;
    last = n;
    trial.frames = n, trial.ball = ball_in(n + 1);
    if (trial.ball.y > ball_height() || judge(trial, series, column, pace, true) != 0) return false;
    plan.start = start, plan.ball = trial.ball, plan.frames = n, plan.way = trial.way, plan.place = trial.place, plan.play_speed = trial.play_speed;
    return true;
  };
  for (int32_t i = first; i > low;)
    if (reaches(--i)) return true;
  last = 0;
  for (int32_t i = first; i < touch - frames(5) && i < first + frames(6);)
    if (reaches(++i)) return true;
  return false;
}

// While a step is under way another one may take its place, up to a frame that depends on pace and turn. True: something new has begun.
bool DribbleRules::change_step() {
  const int32_t now = played(), last = last_change(d.pace, d.turn_class);
  float way = w.stops && !w.faces ? direction(p.position, w.look_at) : w.way;
  const float from = now > turn_from(p.clip) ? p.facing : d.way;
  float turn = math::turn(from, math::wrapped_degrees(way));
  if (cut_past_opponent()) return true;
  if (order.work == 5 || d.begun_with_manner || (w.pace == 0 && (order.looks == 1 || order.looks == 2))) return false;
  int32_t column = turn_class(turn), pace = w.pace;
  const int32_t was = d.turn_class;
  const auto between = [](int32_t v, int32_t least, int32_t most) { return v >= least && v <= most; };
  const float off_ball = angle(math::direction_degrees(s.around.ball.step(1, rate())), p.facing), ball_speed = ball_kmh();
  const bool own_clip = one_of(p.clip, {3410, 3452, 650, 651}), own_series = series_is(d.series, {1, 2, 5, 6, 7, 10, 11, 12, 13, 15});
  bool backs = false;
  if (now < last) {
    if (w.stops && w.looks == 0 && !w.faces && !own_series && !own_clip && off_ball < 22.5f) {
      if (between(was, 7, 10) || (between(was, 6, 11) && ball_speed < 8.0f)) return stop(false), true;
      backs = true;
    }
    if (!own_clip && order.chases && !backs && off_ball < 22.5f && from_body(ball_in(1)).z > 0.1f) return stop(false), true;
  }
  const bool after_check = one_of(static_cast<int32_t>(d.step), {20, 21});
  if (s.constants.checks_steps && static_cast<float>(now) / rate() < 0.31f && !after_check && check_step(column, (!own_series && !own_clip) || backs, backs)) return true;
  if (now >= last || !may_change(last, column, pace)) return false;
  if (w.shields) return go_over_to_table(false);
  if (after_check) return step_after_check(d.step == DribbleStep::after_slow_check);
  if (!w.stops && !turns_freely()) turn = cut_turn(turn), way = from + turn, column = turn_class(turn);
  if (((between(was, 5, 7) && between(column, 1, 3)) || (between(was, 10, 12) && between(column, 14, 16))) && std::fabs(turn) < 135.0f) {
    if (pace == 2 && std::fabs(turn) > 90.0f) pace = 1;
    turn = (turn >= 0.0f ? 1.0f : -1.0f) * 78.0f, way = from + turn, column = turn_class(turn);
  }
  const float speed = between(w.turn_class, 7, 10) && d.pace == 2 && w.pace == 2 ? play_speed(s.abilities.speed, 2, true) : play_speed(s.abilities.acceleration, w.pace);
  int32_t at = now + 1;
  if (const int32_t most = last_change(d.pace, column); most < at) at = most + 1;
  if (straight(was) && !straight(column) && d.step == DribbleStep::stepping) at = 0;
  bool other_side = false;
  if (!series_is(d.series, {1, 2, 5, 6, 7, 10, 11, 12, 13}) && p.clip != 3410 && now > frames(6) && ((between(was, 1, 6) && between(column, 8, 17)) || (between(was, 11, 16) && column <= 9))) {
    other_side = true, at = 0;
    if (now < frames(20)) return false;
  }
  const ClipSet set = changed_set(pace, turn, other_side);
  const anim::Choice clip = choice(set.row, column);
  if (clip.clip < 0 || (d.step == DribbleStep::first_step && d.swapped != set.swapped)) return false;
  if (p.clip == clip.clip && p.mirrored == clip.mirrored && angle(way, d.goal_way) < 28.125f) return false;
  const int32_t touch = touch_frame(clip.clip);
  if (turn_angle(clip.clip, clip.mirrored) != 0.0f && at > turn_from(clip.clip) && at > touch - frames(10)) return false;
  const int32_t least = (was > 9 && column < 8) || (was < 8 && column > 9) ? 2 : 1;
  if (touch - at < least) return false;

  Plan plan{.clip = clip.clip, .start = at, .frames = static_cast<int32_t>(static_cast<float>(touch - at) / speed + 0.5f), .play_speed = speed, .mirrored = clip.mirrored};
  plan.ball = ball_in(plan.frames + 1);
  if (takes_high_ball()) return true;
  const int32_t n = plan.frames;
  plan.way = way_of_step(clip.clip, clip.mirrored, column, turn, from, w.stops);
  int32_t reason = judge(plan, set.series, column, set.pace, true);
  const bool reaches = reason == 0 || find_other_start(plan, set.series, column, set.pace, reason);
  if (!reaches) {
    const bool speeding = d.pace == 2 || series_is(d.series, {3, 4});
    bool gives_up = false;
    if (speeding && d.next_pace == 2 && w.pace == 1) gives_up = true;
    else if (d.next_pace >= w.pace) gives_up = in_the_way(n + frames(4), column, turn, set.pace);
    if (!gives_up || !blocked(reason) || d.next_pace == w.pace) return false;
    run_after();
    enter(DribbleStep::running_after);
    return true;
  }
  d.play_speed = speed;
  d.series = set.series == DribbleSeries::halt && w.faces ? DribbleSeries::halt_and_face : set.series;
  begin(plan, way, column, turn, from, set.pace, w.stops, set.swapped);
  enter(w.stops ? DribbleStep::stopping_ball : DribbleStep::changed_step);
  return true;
}

}  // namespace pes::match
