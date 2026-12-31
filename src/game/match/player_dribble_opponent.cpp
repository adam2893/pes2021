// Steps with the ball that answer an opponent or a change of mind: a step broken off before it has got far and the one that follows, a cut past the man in
// the way, a step with a man at his side, and the first touch that takes him on.
#include <algorithm>
#include <cmath>

#include "match/kick_motion.h"
#include "match/player_dribble_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_up;

namespace {
constexpr int32_t kAheadColumn = 9;
constexpr int32_t kOwnFirstTouch = 17;   // a kind of anim::PersonalTricks (name probable)
bool within(int32_t v, int32_t least, int32_t most) { return v >= least && v <= most; }
}  // namespace

// He wants to the other side, or to stop: he sets his foot down and stands across for a moment. `free`: the present step may be broken off at any pace;
// `halts`: he is to stop. Part of 0x1407AA4E0.
bool DribbleRules::check_step(int32_t column, bool free, bool halts) {
  const int32_t now = played(), was = d.turn_class;
  // `rows` of the clip table: with his usual foot, mirrored, with the other foot, with that one mirrored.
  const auto begins = [&](bool mirrored, bool other, const std::array<int32_t, 4>& rows, DribbleStep step, float start_at) {
    const int32_t clip = choice(rows[static_cast<size_t>(2 * other + mirrored)], kAheadColumn).clip;
    if (p.clip == clip) return false;
    start({clip, mirrored, 0.13333334f, play_speed(s.abilities.acceleration, w.pace), start_at});
    result.feet.lets_go = true;
    enter(step);
    d.asked_way = math::wrapped_degrees(p.facing + (other != mirrored ? 45.0f : -45.0f));
    return true;
  };
  if (free) {
    bool mirrored = false, other = false, turns = false;
    if (now > frames(10) && angle(math::direction_degrees(s.around.ball.step(1, rate())), p.facing) < 45.0f) {
      if (within(was, 3, 7) && within(column, 10, 14)) turns = true, mirrored = other = d.swapped;
      else if (within(was, 10, 14) && within(column, 3, 7)) turns = true, (d.swapped ? mirrored : other) = true;
    }
    if (halts && within(was, 1, 7) && d.swapped) mirrored = other = true;
    else if (halts && within(was, 10, 16)) (d.swapped ? mirrored : other) = true;
    if (turns || halts) {
      const float next = static_cast<float>(now + 1) / rate();
      if (begins(mirrored, other, {1038, 1037, 929, 928}, other ? DribbleStep::checking_other_foot : DribbleStep::checking, other ? next : next + 0.1f)) return true;
    }
  }
  // The same out of standing, when the ball hardly rolls.
  const Vec3 seen = from_body(ball_in(frames(16) + 1));
  if (!(ball_kmh() < 2.0f) || !(std::fabs(seen.x) < 0.5f) || !series_is(d.series, {1, 2, 11, 12, 15}) || now <= frames(6)) return false;
  bool mirrored = false, other = false;
  if (within(was, 1, 7) && within(column, 10, 16)) other = d.swapped;
  else if (within(was, 10, 16) && within(column, 1, 7)) other = !d.swapped, mirrored = true;
  else return false;
  return begins(mirrored, other, {1036, 1035, 1035, 1036}, other ? DribbleStep::slow_checking_other_foot : DribbleStep::slow_checking, 0.2f);
}

bool DribbleRules::still_runs(float least) const { return last_kmh_ahead() >= (std::fabs(w.turn) > 112.5f ? 11.0f : least) && std::fabs(side_of_steps()) <= 67.5f; }

// 0x1407A7940; with the other foot 0x1407A7460
void DribbleRules::checking() {
  const bool other = d.step == DribbleStep::checking_other_foot;
  const int32_t now = played();
  const bool early = now < blend_out(p.clip);
  steer_after_ball();
  if (level(ball_in(1), p.position) < 0.3f) {   // half a step on; his direction counts twice, as in the original
    const Vec3 step = math::turned(0.5f * last_step(), p.facing);
    result.glide = BodyOrder::Glide{.to = step + p.position, .frames = 1, .first = step, .last = step};
  }
  if (w.stops && order.manner != 2 && !w.shields) return stop(now <= blend_out(p.clip));
  if (static_cast<float>(now) < rate() * (other ? 0.4f : 0.35f)) return;
  const bool runs = still_runs(other ? 8.0f : 2.5f), shields = w.shields && !w.stops_at_first && early;
  if (shields && (!other || runs) && (go_over_to_table(false) || !other)) return;
  if (runs) {
    if (early && step_after_check(false)) return;
    if (static_cast<float>(now) >= rate() * (other ? 0.6f : 0.55f) || !early) new_step(other ? now < first_exit() : early);
  } else if (!early || (order.manner != 2 && !order.chases && !w.stops && !w.next_26)) {
    start_stepping(early);
  }
}

// 0x1407B2A10; with the other foot 0x1407B26B0
void DribbleRules::slow_checking() {
  const bool other = d.step == DribbleStep::slow_checking_other_foot;
  const int32_t now = played();
  const bool early = now < blend_out(p.clip);
  face(p.facing);
  if (!early) return stop(false);
  if (static_cast<float>(now) < rate() * (other ? 0.4f : 0.35f) || w.stops) return;
  if (w.shields && !w.stops_at_first && go_over_to_table(false)) return;
  if (still_runs(8.0f)) {
    if (!step_after_check(false) && static_cast<float>(now) >= rate() * (other ? 0.6f : 0.55f)) new_step(!other || now < first_exit());
  } else if (order.manner != 2 && !order.chases && !w.next_26 && !step_after_check(true)) {
    start_stepping(true);
  }
}

// The step out of it, to the side he now wants to; it may still be changed for another one. 0x1407BDAA0, and out of a slow check 0x1407C1290
bool DribbleRules::step_after_check(bool slow) {
  if (ball_in(1).y > 0.5f) return false;
  const int32_t now = played();
  const float speed = play_speed(s.abilities.dribbling, w.pace);
  float turn = math::turn(w.from, math::wrapped_degrees(w.asked_way));
  int32_t column = turn_class(turn);
  if (!slow && w.shields && !w.stops_at_first && now < blend_out(p.clip)) return go_over_to_table(false), true;
  const DribbleStep step = slow ? DribbleStep::after_slow_check : DribbleStep::after_check;
  const bool again = d.step == step, other_foot = d.step == (slow ? DribbleStep::slow_checking_other_foot : DribbleStep::checking_other_foot);
  const bool swapped = again || other_foot ? d.swapped : !d.swapped;
  int32_t row = (slow ? 933 : 931) - swapped;
  if (!slow && last_kmh_ahead() > 22.0f && std::fabs(turn) < 45.0f) row = 897 - swapped;
  if (choice(row, column).clip < 0) column = column_beside(animation.choices, row, column), turn = column_angle(column);
  const anim::Choice clip = choice(row, column);
  if (p.clip == clip.clip && p.mirrored == clip.mirrored) return false;

  const int32_t touch = touch_frame(clip.clip);
  const float to = w.from + (straight(column) ? turn : rest_of_turn(clip.clip, clip.mirrored, turn, true));
  Plan plan{.clip = clip.clip, .way = slow ? to : turned_towards(w.from, to, 11.25f), .play_speed = speed, .mirrored = clip.mirrored};
  int32_t last = 0;
  plan.start = std::max(again ? now + 2 : static_cast<int32_t>(rate() * 0.1f), 0);
  for (int32_t tries = 0; tries < 36 && plan.start >= 0; ++tries, --plan.start) {
    plan.frames = static_cast<int32_t>(static_cast<float>(touch - plan.start) / speed + 0.5f);
    if (plan.frames >= frames(10)) {
      if (plan.frames > frames(25)) return false;
      if (plan.frames == last) continue;
      last = slow ? plan.frames : touch;   // the first one means to keep the frames as well, but keeps the clip's
      plan.ball = ball_in(plan.frames + 1);
      if (judge(plan, DribbleSeries::normal, column, 1, !slow) == 0) {
        d.play_speed = speed, d.series = slow ? DribbleSeries::after_slow_check : DribbleSeries::after_check;
        begin(plan, w.asked_way, column, turn, w.from, 1, false, swapped);
        enter(step);
        return true;
      }
    }
    if (again) return false;
  }
  return false;
}

// Whether somebody stands or comes where a cut to this side would lead him past. 0x1407B8420
bool DribbleRules::opponent_to_pass(int32_t column) const {
  const int32_t was = d.turn_class;
  switch (column) {
    case 5: if (!within(was, 5, 6)) return false; break;
    case 6: if (!within(was, 5, 7)) return false; break;
    case 7: if (!within(was, 6, 8)) return false; break;
    case 8: if (was != 11 && !within(was, 7, 9)) return false; break;
    case 9: if (!within(was, 8, 11)) return false; break;
    case 10: if (!within(was, 9, 11)) return false; break;
    case 11: if (!within(was, 10, 12)) return false; break;
    case 12: if (!within(was, 11, 12)) return false; break;
    default: return false;
  }
  const int32_t other = opponent(0.0f, 0.0f, 112.5f);
  if (other > 21) return false;
  const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
  const Vec3 ball = ball_in(frames(8) + 1), there = plus(him.position, static_cast<float>(frames(16) + 1), him.step), next = him.position + him.step;
  const float distance = level(ball, there), to_him = direction(ball, there), side = turn_between(to_him, d.goal_way);
  const bool to_left = turn_between(p.facing, d.goal_way) <= 0.0f;   // which side is which is probable
  const float least = to_left ? -56.25f : -33.75f, most = to_left ? 33.75f : 56.25f;
  float near = 1.5f;
  if (him.kmh > 13.5f && std::fabs(turn_between(him.way, d.goal_way)) < 67.5f) near = 0.0f;
  if (std::fabs(turn_between(p.facing, direction(p.position, next))) < 45.0f) {
    const bool crosses = std::fabs(turn_between(to_him, him.way)) >= 112.5f || std::fabs(turn_between(him.way, d.goal_way)) >= 45.0f;
    near = crosses ? ramp_up(him.kmh, 8.0f, 22.0f) * 0.3f + 1.0f : 0.9f;
  }
  if (straight(column) && angle(him.facing, him.way) < 11.25f && angle(him.facing, p.facing) < 22.5f) return false;
  if (!(near > distance)) return false;
  if (side > least && side < most) return true;
  return straight(column) && std::fabs(turn_between(direction(ball_in(1), next), p.facing)) < 22.5f;
}

// While a step has hardly begun: another one past the opponent who is in its way. 0x1407BE200
bool DribbleRules::cut_past_opponent() {
  if (series_is(d.series, {5, 16})) return false;
  const int32_t now = played();
  if (now < static_cast<int32_t>(rate() * 0.2f) || now > static_cast<int32_t>(rate() * 0.25f)) return false;
  const float asked = w.stops && !w.faces ? direction(p.position, w.look_at) : w.way, turn = math::turn(d.way, math::wrapped_degrees(asked));
  const int32_t column = turn_class(turn);
  if (!opponent_to_pass(column)) return false;
  const bool out_of_standing = series_is(d.series, {1, 2, 11, 12});
  const int32_t first = static_cast<int32_t>(rate() * (static_cast<float>(now) / rate() + 0.05f));
  Plan plan{.play_speed = play_speed(s.abilities.dribbling, w.pace)};
  enum class Outcome { reaches, fails, no_clip };
  const auto attempt = [&](int32_t row) {
    const anim::Choice clip = choice(row + !d.swapped, column);
    if (clip.clip < 0 || (p.clip == clip.clip && p.mirrored == clip.mirrored && angle(asked, d.goal_way) < 22.5f)) return Outcome::no_clip;
    plan.clip = clip.clip, plan.mirrored = clip.mirrored;
    plan.way = way_of_step(clip.clip, clip.mirrored, column, turn, d.way, w.stops);
    const int32_t touch = touch_frame(clip.clip);
    bool reaches = false;
    for (int32_t i = 0; i < 2 && first - i >= 0; ++i) {   // the second start decides, whatever the first one gave
      plan.start = first - i, plan.frames = static_cast<int32_t>(static_cast<float>(touch - first + i) / plan.play_speed + 0.5f), plan.ball = ball_in(plan.frames + 1);
      reaches = judge(plan, DribbleSeries::dodge, column, w.pace, true) == 0;
    }
    return reaches ? Outcome::reaches : Outcome::fails;
  };
  Outcome found = Outcome::fails;
  if (s.steps_on_ball || s.abilities.dribbling > 89) found = attempt(out_of_standing ? 809 : 886);
  if (found == Outcome::fails) found = attempt(out_of_standing ? 807 : 884);
  if (found != Outcome::reaches) return false;
  d.play_speed = plan.play_speed, d.series = DribbleSeries::dodge;
  begin(plan, asked, column, turn, d.way, w.pace, false, p.mirrored);
  d.asked_way = math::wrapped_degrees(w.faces ? w.way : asked);
  enter(w.stops ? DribbleStep::stopping_ball : DribbleStep::changed_step);
  return true;
}

// With an opponent at his side: the ball stays close. Part of 0x1407AD150 and 0x1407C0BE0
bool DribbleRules::opponent_at_side() const {
  const float strength = ability_share(static_cast<float>(s.around.physical)), soon = static_cast<float>(frames(8)), since = static_cast<float>(s.since_dodge);
  const float dodged = since <= 0.0f ? 1.0f : since >= soon ? 0.0f : (since - soon) / (0.0f - soon);
  const int32_t other = nearest_opponent(s.around, p.facing, dodged * 0.3f + (1.0f - strength * strength * 0.3f) * s.constants.close_metres, 0.0f, 180.0f, true);
  if (other > 21) return false;
  const Vec3 him = math::turned(s.around.players[static_cast<size_t>(other)].position - p.position, against(direction(p.position, ball_in(1))));
  return !(std::fabs(him.x) < 0.4f && him.z < 0.6f && him.z > 0.3f);   // not when he is at the ball already
}

bool DribbleRules::step_close() {
  if (ball_in(1).y > 0.5f) return false;
  const float speed = play_speed(static_cast<uint8_t>(s.around.balance), pace_asked());
  float turn = math::turn(w.from, math::wrapped_degrees(w.asked_way));
  int32_t column = turn_class(turn);
  const bool swapped = swapped_for(column, ball_in(frames_to_touch(speed, 0, -1) + 1), Foot::natural);
  const int32_t row = 921 - swapped;
  if (choice(row, column).clip < 0) column = column_beside(animation.choices, row, column), turn = column_angle(column);
  const anim::Choice clip = choice(row, column);
  if (p.clip == clip.clip && p.mirrored == clip.mirrored) return false;
  const float skill = ability_share(static_cast<float>(s.around.balance));
  Plan plan{.clip = clip.clip, .way = w.from + (straight(column) ? turn : rest_of_turn(clip.clip, clip.mirrored, turn, true)), .play_speed = speed, .mirrored = clip.mirrored};
  const int32_t first = std::max(animation.info.touches.at(clip.clip).frame * 2 - 12, 0) + std::min(static_cast<int32_t>(skill * skill * 5.0f), 4);
  int32_t last = 0;
  for (int32_t from = first; from >= 0 && from > first - 36; --from) {
    plan.start = from, plan.frames = frames_to_touch(speed, from, clip.clip);
    if (plan.frames < frames(10)) continue;
    if (plan.frames > frames(25)) return false;
    if (plan.frames == last) continue;
    last = plan.frames;
    plan.ball = ball_in(plan.frames + 1);
    if (judge(plan, DribbleSeries::close, column, 1, false) != 0) continue;
    d.series = DribbleSeries::close, d.play_speed = speed;
    plan.start = clip_frames(from);
    begin(plan, w.asked_way, column, turn, w.from, 1, false, swapped);
    enter(DribbleStep::close_step);
    return true;
  }
  return false;
}

// Straight on, but the ball goes over to the side of the other foot. 0x1407C00F0 without its beginning, which is the table's
bool DribbleRules::step_across() {
  if (w.pace == 2 || ball_in(1).y > 0.5f) return false;
  const float speed = play_speed(s.abilities.acceleration, w.pace), turn = math::turn(w.from, math::wrapped_degrees(w.asked_way));
  const int32_t column = turn_class(turn);
  const bool swapped = swapped_for(column, ball_in(frames_to_touch(speed, 0, -1) + 1), Foot::natural);
  const anim::Choice clip = choice(927 - swapped, column);
  if (clip.clip < 0 || !straight(column)) return false;

  float least = 0.2f;   // metres that the ball is to his side
  if (const int32_t other = s.steps_on_ball ? opponent(7.0f, 0.0f, 157.5f) : 255; other <= 21) {
    const MoveNeighbour& him = s.around.players[static_cast<size_t>(other)];
    const Vec3 there = plus(him.position, static_cast<float>(frames(8) + 1), him.step);
    const float side = turn_between(p.facing, direction(p.position, there)), wide = std::fabs(side), distance = level(p.position, there), line = turn_between(p.facing, s.around.to_line);
    const bool beside = wide > 45.0f && wide < 135.0f && distance < 3.0f && (swapped ? side < 0.0f : side > 0.0f);
    const bool ahead = wide > 22.5f && wide < 112.5f && distance < 7.0f && (swapped ? side > 0.0f && line >= 0.0f : side < 0.0f && line < 0.0f);
    if (beside || ahead) least = 0.001f;
  }
  const int32_t now = played(), touches = static_cast<int32_t>(animation.info.touches.of(p.clip).size());
  // After a touch with the same foot he needs a moment.
  const bool waits = touches > 0 && p.mirrored == clip.mirrored && now < touch_frame(p.clip, std::min(touches - 1, s.touch)) + frames(6);
  Plan plan{.clip = clip.clip, .way = way_of_step(clip.clip, clip.mirrored, column, turn, w.from, true), .play_speed = speed, .mirrored = clip.mirrored};
  const int32_t first = std::max(animation.info.touches.at(clip.clip).frame * 2 - 14, 0);
  int32_t last = 0;
  for (int32_t from = first; from >= 2 && from > first - 20; --from) {
    plan.start = from, plan.frames = frames_to_touch(speed, from, clip.clip);
    if (plan.frames < frames(10)) continue;
    if (plan.frames > frames(20)) return false;
    if (plan.frames == last) continue;
    last = plan.frames;
    plan.ball = ball_in(plan.frames + 1);
    const float x = from_body(plan.ball).x, off = std::fabs(x);
    if (least > off || (off >= 0.1f && (x >= 0.0f) != swapped) || waits) continue;
    if (judge(plan, DribbleSeries::normal, column, 1, false) != 0) continue;
    d.series = DribbleSeries::normal, d.play_speed = speed;
    plan.start = clip_frames(from);
    begin(plan, w.asked_way, column, turn, w.from, 1, false, swapped);
    enter(DribbleStep::stepping);
    return true;
  }
  return false;
}

// Row of the clips in which he plays the ball a little ahead of a waiting opponent: some players have one of their own.
int32_t DribbleRules::draw_own_touch() {
  int32_t row = random.chance(50) ? 918 : 917;
  if (animation.personal_tricks.has(s.number, kOwnFirstTouch) && random.chance(70)) row = 914;
  else if (random.chance(50)) row = 916 - random.chance(50);
  return row;
}

// The first touch at an opponent between him and the goal. 0x1407BF870
bool DribbleRules::take_on() {
  if (ball_in(1).y > 0.5f || (w.stops && w.looks != 0 && order.manner != 2) || order.chases || w.next_26 || w.shields) return false;
  const int32_t other = opponent(12.0f, 0.0f, 112.5f);
  const float to_line = s.around.to_line;
  if (other > 21 || std::fabs(turn_between(p.facing, to_line)) > 112.5f) return false;
  if (std::fabs(turn_between(direction(p.position, s.around.players[static_cast<size_t>(other)].position), to_line)) > 45.0f) return false;

  const float speed = play_speed(s.abilities.dribbling, w.pace), turn = math::turn(w.from, math::wrapped_degrees(to_line)), ball_speed = ball_kmh(), kmh = s.around.kmh;
  int32_t column = turn_class(turn), row = 1011;
  if (ball_speed > 13.5f) return false;
  if (ball_speed < 3.5f) row = draw_own_touch();
  else if (ball_speed < 11.0f && kmh < 13.5f) row = 1010;
  else if ((kmh > 13.5f && ball_speed > 5.0f) || (ball_speed > 11.0f && kmh > 11.0f)) row = 963;
  const bool swapped = std::fabs(turn) < 5.625f ? s.abilities.left_footed : turn >= 0.0f;
  if (choice(row, column).clip < 0) column = column_beside(animation.choices, row, column);
  const int32_t clip = choice(row, column).clip, n = static_cast<int32_t>(static_cast<float>(touch_frame(clip)) / speed + 0.5f);
  if (n < frames(10) || n > frames(25)) return false;
  Plan plan{.clip = clip, .frames = n, .ball = ball_in(n + 1), .play_speed = speed, .mirrored = swapped};
  plan.way = turned_towards(w.from, w.from + (straight(column) ? 0.0f : rest_of_turn(clip, swapped, 0.0f, true)), 11.25f);
  if (judge(plan, DribbleSeries::normal, column, 0, false) != 0) return false;
  d.play_speed = speed, d.series = DribbleSeries::after_check;
  begin(plan, p.facing, column, 0.0f, w.from, 0, false, swapped);
  enter(DribbleStep::received_moving);
  return true;
}

}  // namespace pes::match
