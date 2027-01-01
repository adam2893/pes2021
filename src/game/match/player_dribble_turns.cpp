// Turns on the spot with the ball at his feet: they stop a ball that comes to him, or bring him to face a point. And how he waits with the ball.
#include <algorithm>
#include <cmath>

#include "match/player_dribble_rules.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kTurnRow = 820, kStoppingRow = 821, kPressedStoppingRow = 823, kAheadColumn = 9;
constexpr uint32_t kOwnStance = 1631;   // the one player of the game's data who waits in a stance of his own; 0x140A641D0
}  // namespace

// Somebody closes in on him from behind. 0x1407B73D0
bool DribbleRules::pressed_from_behind() const {
  const float n = static_cast<float>(frames(8));
  for (const MoveOpponent& o : s.around.opponents) {
    if (o.player > 21) continue;
    if (o.distance_squared > 4.0f) return false;
    if (o.down || angle(p.facing, o.way) < 90.0f) continue;
    const MoveNeighbour& him = s.around.players[static_cast<size_t>(o.player)];
    const Vec3 there = plus(him.position, n, him.expected_step(rate()));
    if (std::fabs(turn_between(p.facing, him.facing)) < 90.0f && std::fabs(turn_between(direction(there, p.position), him.facing)) < 67.5f) return true;
  }
  return false;
}

int32_t DribbleRules::stopping_row() const { return (pressed_from_behind() ? kPressedStoppingRow : kStoppingRow) + s.abilities.left_footed; }

// The first start of such a clip at which the ball is low enough at its touch.
std::optional<int32_t> DribbleRules::start_for_low_ball(int32_t clip) const {
  for (int32_t from = 0; from < 12; ++from)
    if (ball_in(frames_to_touch(d.play_speed, from, clip) + 1).y <= ball_height()) return from;
  return std::nullopt;
}

// A step that brings him to the ball wherever that is, without asking whether he gets there. 0x1407C3690
void DribbleRules::begin_turn(anim::Choice clip, int32_t start_at, float way, int32_t column, float turn) {
  Plan plan{.clip = clip.clip, .start = start_at, .mirrored = clip.mirrored};
  plan.way = p.facing + (straight(column) ? turn : rest_of_turn(clip.clip, clip.mirrored, turn, true));
  plan.frames = static_cast<int32_t>(static_cast<float>(touch_frame(clip.clip) - start_at) / d.play_speed + 0.5f);
  plan.ball = ball_in(plan.frames + 1);
  plan.place = place_for_ball(animation, clip.clip, clip.mirrored, 0, {p.position, p.facing, last_step(), body(), rate()}, math::wrapped_degrees(plan.way), plan.ball);
  const float facing = keep_step(plan, way, column, turn, p.facing, w.pace, true, false);

  BodyOrder::Glide glide{.to = plan.place, .frames = plan.frames + 1, .first = last_step()};
  if (d.series == DribbleSeries::halt) {   // he goes over to a steady speed, one that his present one may become
    const float share = ability_share(static_cast<float>((s.abilities.dribbling + s.abilities.speed) / 2)), now = s.around.kmh;
    float top = 28.0f - (5.0f - share * share * 5.0f), kmh;
    if (!straight(column)) top = top * (column == 6 || column == 11 ? 0.86f : column == 7 || column == 10 ? 0.93f : 0.78f);
    if (w.pace == 0) kmh = now < 13.5f ? now + 2.0f > 13.5f ? 13.5f : std::max(0.0f, now + 2.0f) : now - 2.0f > 16.0f ? 16.0f : std::max(13.5f, now - 2.0f);
    else if (w.pace == 2) kmh = top > now ? now + 2.0f > top ? top : std::max(0.0f, now + 2.0f) : now - 2.0f > top + 2.0f ? top + 2.0f : std::max(top, now - 2.0f);
    else kmh = now < 16.0f ? now + 6.0f > 16.0f ? 16.0f : std::max(0.0f, now + 6.0f) : now - 6.0f > top ? top : std::max(16.0f, now - 6.0f);
    glide.last = per_frame(kmh, rate()) * math::unit(last_step());
  } else {
    glide.last = math::turned(step_at_touch(animation, clip.clip, clip.mirrored, 0, d.play_speed, body(), rate()), plan.way);
  }
  result.glide = glide;

  const float seconds = static_cast<float>(plan.frames) / rate();
  const bool low = body_low(5);
  finish_step(plan, facing, seconds, false, low ? std::min(0.23333333f, seconds) : 0.16666667f, low ? 0.13333334f : 0.1f);
  d.touch_place = plan.ball;
}

// The ball comes to him: he turns to the point he looks at and stops it on the way. False: it stays too high for that.
bool DribbleRules::stop_coming_ball() {
  const float way = direction(p.position, w.look_at), turn = turn_between(p.facing, way);
  const int32_t column = turn_class(turn);
  const anim::Choice clip = choice(stopping_row(), column);
  d.series = DribbleSeries::halt;
  const std::optional<int32_t> from = start_for_low_ball(clip.clip);
  if (!from) return false;
  begin_turn(clip, clip_frames(*from), way, column, turn);
  d.asked_way = math::wrapped_degrees(way);
  enter(DribbleStep::stopping_turn);
  return true;
}

// He faces the point he looks at, unless he nearly does. `rolls`: the ball does, and he stops it with the turn; `whole`: he may turn all the way round at once.
bool DribbleRules::turn_to_point(bool rolls, bool whole) {
  const float way = direction(p.position, w.look_at);
  float turn = turn_between(p.facing, way);
  int32_t column = turn_class(turn);
  if (!whole && (column <= 3 || column >= 14)) turn = column <= 3 ? -78.0f : 78.0f, column = turn_class(turn);
  if (column >= 7 && column <= 10) return false;
  const anim::Choice clip = choice(rolls ? stopping_row() : kTurnRow, column);
  d.series = rolls ? DribbleSeries::halt : DribbleSeries::halt_10;
  begin_turn(clip, 0, way, column, turn);
  if (rolls) d.asked_way = math::wrapped_degrees(way);
  enter(rolls ? DribbleStep::stopping_turn : DribbleStep::turning_to_point);
  return true;
}

void DribbleRules::turning_to_point() {   // 0x1407B01E0
  if (w.shields) return void(go_over_to_table(false));
  const int32_t now = played(), first = first_exit();
  if (now >= first && !w.stops && !w.next_26 && order.manner != 2) return start_stepping(false);
  const float distance = level(w.ball, p.position);
  if (ball_comes_to_him() && distance < 0.8f && stop_coming_ball()) return;
  const bool turns_again = w.looks == 2 && distance < 1.0f && now >= first && std::fabs(turn_between(p.facing, direction(p.position, w.look_at))) > 22.5f;
  if (now < blend_out(p.clip) && !turns_again) return;
  stand();
  enter(DribbleStep::waiting);
}

void DribbleRules::stopping_turn() {   // 0x1407ACB70
  const int32_t out = blend_out(p.clip);
  if (passes(touch_frame(p.clip, s.touch)) && s.touch_counts) d.pace = d.next_pace, touch_ball();
  if (played() >= out) {
    stand();
    return enter(DribbleStep::waiting);
  }
  if (w.stops || w.next_26 || order.manner == 2 || order.chases) return;
  if (w.shields && !w.stops_at_first && go_over_to_table(false)) return;
  start_stepping(false);
}

// He waits with the ball before an opponent who stands between him and the goal: a stance of its own, for some players theirs. Part of 0x1407ABBF0
bool DribbleRules::wait_for_opponent(float distance, float ball_speed) {
  if (opponent(6.0f, 0.0f, 67.5f) > 21 || d.step == DribbleStep::received) return false;
  if (!(std::fabs(turn_between(p.facing, s.around.to_line)) < 45.0f) || !(distance < 0.8f) || !(ball_speed < 1.0f)) return false;
  if (!(angle(p.facing, direction(p.position, w.ball)) < 45.0f) || s.crossfades) return false;
  const int32_t row = s.number == kOwnStance ? 919 : draw_own_touch();
  d.pace = 0, d.spin_at = 0, d.new_facing = p.facing;
  start({choice(row, kAheadColumn).clip, s.abilities.left_footed, 0.2f});
  enter(DribbleStep::received);
  return true;
}

}  // namespace pes::match
