// The shared part of a step with the ball: what is wanted, how fast the clip plays, whether it reaches the ball, and its start.
#include "match/player_dribble.h"

#include <algorithm>
#include <cmath>

#include "match/player_dribble_rules.h"
#include "match/section_reader.h"
#include "match/trap_choice.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
using math::ramp_up;

int32_t DribbleView::frame_of(int32_t of_30, float speed) const { return anim::match_frames(of_30, speed, rate()); }
int32_t DribbleView::clip_frames(int32_t of_60, float speed) const {
  return static_cast<int32_t>(static_cast<float>(static_cast<int32_t>(static_cast<float>(of_60) / speed + 0.5f)) * rate() / 60.0f + 0.5f);
}
int32_t DribbleView::touch_frame(int32_t clip, int32_t touch, float speed) const { return frame_of(animation.info.touches.at(clip, static_cast<size_t>(touch)).frame, speed); }
int32_t DribbleView::blend_out(int32_t clip, float speed) const { return frame_of(animation.info.ends.at(clip).blend_out, speed); }
int32_t DribbleView::turn_from(int32_t clip) const { return frame_of(animation.info.turns.at(clip).from); }
int32_t DribbleView::turn_to(int32_t clip) const { return frame_of(animation.info.turns.at(clip).to); }
float DribbleView::turn_angle(int32_t clip, bool mirrored) const { return static_cast<float>(animation.info.turns.at(clip).angle) * (mirrored ? -1.0f : 1.0f); }

// The clip comes past this frame of the match now.
bool DribbleView::passes(int32_t frame) const {
  return comes_past(frame, s.clip_seconds, s.clip_speed, rate());
}

int32_t DribbleView::last_foot() const {
  return foot_after(animation, p.clip, p.mirrored, played(), rate());
}

float DribbleView::ball_kmh() const {
  const Vec3 step = ball_in(2) - ball_in(1);
  return kmh_from(std::sqrt(step.z * step.z + step.x * step.x), rate());
}
float DribbleView::ball_way() const { return s.around.match.ball_way; }
float DribbleView::ahead_kmh() const { return kmh_from(math::turned(s.around.recent_step, p.facing * -1.0f).z, rate()); }
float DribbleView::side_of_steps() const { return turn_between(p.facing, math::direction_degrees(last_step())); }
float DribbleView::last_kmh_ahead() const { return kmh_from(math::turned(last_step(), p.facing * -1.0f).z, rate()); }
float DribbleView::ability_share(float ability, float most) { return ramp_up(ability, 40.0f, most); }

float DribbleRules::cut_turn(float turn) const {
  switch (turn_class(turn)) {
    case 3: return -134.0f;
    case 4: return d.pace == 2 ? -67.5f : -78.0f;
    case 13: return d.pace == 2 ? 67.5f : 78.0f;
    case 14: return 134.0f;
    default: return turn;
  }
}

float DribbleRules::rest_of_turn(int32_t clip, bool mirrored, float turn, bool any_side) const {
  return match::rest_of_turn(turn_angle(clip, mirrored), turn, any_side);
}

float DribbleRules::way_of_step(int32_t clip, bool mirrored, int32_t column, float turn, float from, bool any_side) const {
  return straight(column) ? turn + from : rest_of_turn(clip, mirrored, turn, any_side) + from;
}

float DribbleView::play_speed(uint8_t ability, int32_t pace, bool wide) const {
  const float small = faster_when_small(s.around.runner.body);
  uint8_t own = ability, first = s.abilities.dribbling, second = s.abilities.tight_possession;
  if (const int32_t energy = s.around.runner.short_energy; energy <= 20) {
    const auto lowered = [&](uint8_t v) { return static_cast<uint8_t>(v + energy - 20); };
    own = lowered(own), first = lowered(first), second = lowered(second);
  }
  const float share = ability_share(static_cast<float>((own + (pace == 2 ? first : second)) / 2), 99.0f), squared = share * share;
  if (wide) return (small + 0.92f) + squared * 0.1f;
  if (pace != 2) return squared * 0.2f + 0.95f;
  return (small * 0.75f + (squared * 0.04375f + 0.95f)) + squared * 0.1f;
}

int32_t DribbleRules::frames_to_touch(float speed, int32_t start_of_60, int32_t clip) const {
  const int32_t touch = clip < 0 ? clip_frames(20) : touch_frame(clip);
  const int32_t n = static_cast<int32_t>(static_cast<float>(touch - clip_frames(start_of_60)) / speed + 0.5f);
  return n < 1 ? clip_frames(20) : n;
}

int32_t DribbleView::last_change(int32_t pace, int32_t column) const {
  static constexpr int32_t kFrames[3][18] = {{10, 10, 12, 14, 16, 16, 18, 18, 18, 18, 18, 18, 16, 16, 14, 12, 10, 10},
                                             {8, 9, 10, 12, 16, 16, 16, 18, 18, 18, 18, 16, 16, 16, 12, 10, 9, 8},
                                             {8, 8, 9, 9, 11, 12, 14, 16, 16, 16, 16, 14, 12, 11, 9, 9, 8, 8}};
  return clip_frames(kFrames[std::clamp(pace, 0, 2)][column]);
}

float DribbleView::highest_pace() const {
  const float share = ability_share(static_cast<float>(s.abilities.dribbling), 99.0f);
  return match::highest_pace(s.around.runner) * (share * share * 0.025f + 0.975f);
}

void DribbleRules::judge_pace() {
  const float ahead = last_kmh_ahead();
  if (s.around.last_by_table || one_of(s.around.last_action, {5, 7, 18, 72})) {   // those say how they ended
    const int32_t ended = s.around.speed_class;
    const bool may_stand = ended == 2 && !one_of(p.clip, {3869, 3870});
    d.pace = ended == 0 || (may_stand && ahead < 5.0f) ? 0 : ended == 4 ? 2 : 1;
  } else if (ahead < 8.0f || (ahead <= 11.0f && level(ball_in(1), p.position) < 0.5f)) {
    d.pace = 0;
  } else {
    d.pace = ahead >= 22.0f ? 2 : 1;
  }
}

// The ball rolls towards him, against the way he faces or across it.
bool DribbleRules::ball_comes_to_him() const {
  const int32_t later = frames(25.0f);
  const float side = std::fabs(math::turn(p.facing, direction(ball_in(0), ball_in(later))));
  const auto step = [&](int32_t i) {
    const Vec3 v = ball_in(i + 1) - ball_in(i);
    return kmh_from(std::sqrt(v.z * v.z + v.x * v.x), rate());
  };
  if (side < 85.0f || step(later) < 0.5f) return false;
  const auto from_him = [&](int32_t i) {
    const Vec3 v = p.position - ball_in(i);
    return v.y * v.y + v.x * v.x + v.z * v.z;
  };
  return from_him(later + 1) > from_him(later + 2) || side >= 157.5f;
}

bool DribbleRules::may_turn_little(float turn) const {
  if (settled(d.series) && std::fabs(turn) < 78.75f) return false;
  const float most = std::fabs(math::turn(p.facing, ball_way())) < 45.0f && ball_kmh() > 11.0f && std::fabs(turn) > 78.75f ? 4.0f : 8.0f;
  return most >= s.around.kmh && s.pace < 0.55f;
}

bool DribbleRules::turns_freely() const {
  const bool starts = series_is(d.series, {1, 2, 11, 12});
  if (!series_is(d.series, {5, 10}) && !starts && d.step != DribbleStep::waiting && d.step != DribbleStep::waiting_2 && d.step != DribbleStep::received && d.step != DribbleStep::first_step) return false;
  if (d.step != DribbleStep::first_step && !starts) return true;
  return played() <= last_change(d.pace, d.turn_class);
}

void DribbleRules::prepare() {
  w = {};
  w.pace = pace_asked();
  const float speed = play_speed(s.abilities.acceleration, w.pace);
  w.way = level_squared(p.position, order.target) == 0.0f ? p.facing : direction(p.position, order.target);
  w.asked_way = w.way;
  int32_t soon = static_cast<int32_t>(static_cast<float>(clip_frames(20) - clip_frames(0)) / speed + 0.5f);
  if (soon < 1) soon = clip_frames(20);
  w.ball = ball_in(soon + 1);
  w.from = p.facing;
  // A ball to one side: turns count from a direction nearer to it.
  const float side = from_body(w.ball).x;
  if (std::fabs(side) > 0.5f || (side > 0.25f && !s.abilities.left_footed) || (side < -0.25f && s.abilities.left_footed)) {
    const float ball = direction(p.position, w.ball), to_ball = math::turn(p.facing, ball), to_way = turn_between(p.facing, w.asked_way);
    if (same_side(to_ball, to_way) || (std::fabs(to_ball) < 22.5f && std::fabs(to_way) < 22.5f)) w.from = turned_towards(p.facing, ball, 22.5f);
  }
  w.way = math::wrapped_degrees(w.way);
  if (w.pace == 2) {   // at full speed only so much
    const float turn = math::turn(w.from, w.way), most = d.pace == 1 ? s.constants.most_running : d.pace == 2 ? s.constants.most_sprinting : s.constants.most_close;
    if (std::fabs(turn) > most && std::fabs(turn) < 112.5f) w.way = math::wrapped_degrees(w.from + (turn >= 0.0f ? 1.0f : -1.0f) * most);
  }
  w.way = math::wrapped_degrees(w.way);
  w.turn = math::turn(w.from, w.way);
  w.looks = order.looks, w.look_at = order.look_at;
  w.stops = w.stops_at_first = order.speed == 0.0f;
  if (w.stops && w.looks != 1 && w.looks != 2 && ball_comes_to_him()) w.looks = 1, w.look_at = math::turned({0.0f, 0.0f, 1.0f}, p.facing) + p.position;

  // Half turns go to the side away from an opponent close by.
  w.turn_class = turn_class(w.turn);
  if (straight_back(w.turn_class)) {
    const MoveOpponent& near = s.around.opponents[0];
    if (near.player <= 21 && std::sqrt(near.distance_squared) <= 4.0f) {
      const float to_him = math::turn(p.facing, math::wrapped_degrees(near.way));
      if (w.turn_class == 17 && to_him > 0.0f) w.turn = -180.0f;
      else if (w.turn_class == 0 && to_him < 0.0f) w.turn = 180.0f;
      w.turn_class = turn_class(w.turn);
    }
  }
  w.shields = order.work == 5 && order.wait == -1.0f && !order.chases && order.manner != 2;
  w.next_26 = order.next == 26;
  w.long_touch = order.long_touch;
  w.small_turns = may_turn_little(w.turn);
  if (!turns_freely() && !w.small_turns) set_turn(cut_turn(w.turn));
  if (std::fabs(w.turn) < 135.0f && s.around.kmh > 13.5f && (d.pace == 1 || d.pace == 2) && ((w.turn_class >= 1 && w.turn_class <= 3) || (w.turn_class >= 14 && w.turn_class <= 16))) {
    set_turn((w.turn >= 0.0f ? 1.0f : -1.0f) * (d.pace == 2 ? 50.625f : 78.0f));
    if (w.pace == 2) w.pace = 1;
  }
  if (d.pace != 2 || w.stops || w.looks != 0 || (w.turn_class >= 4 && w.turn_class <= 13)) return;
  // Out of a sprint he does not turn right back: he stops the ball and faces the new way first.
  const bool before_touch = touch_frame(p.clip) >= played();
  switch (d.step) {
    case DribbleStep::waiting: case DribbleStep::waiting_2: case DribbleStep::received: case DribbleStep::stopping_ball: return;
    case DribbleStep::first_step: if (before_touch) return; break;
    case DribbleStep::closing_in: if (w.small_turns) return; break;
    case DribbleStep::changed_step: if (settled(d.series) && before_touch) return; break;
    default: break;
  }
  w.stops = w.faces = true, w.looks = 2;
  const float turn = straight_back(w.turn_class) ? 135.0f : 90.0f;
  w.look_at = math::turned({0.0f, 0.0f, 1.0f}, math::wrapped_degrees(w.turn_class > 3 ? w.from + turn : w.from - turn)) + p.position;
}

void DribbleRules::set_turn(float turn) { w.turn = turn, w.turn_class = turn_class(turn), w.way = turn + w.from; }

bool DribbleRules::ball_gets_high() {
  if (d.high_frame == s.around.match.frame) return d.ball_high;
  bool high = false;
  for (int32_t i = 7; !(high = ball_in(i).y > ball_height()) && i <= 20;) ++i;
  if (order.long_touch && s.abilities.lifts) high = true;
  if (high && order.chases && ball_kmh() > 16.0f && std::fabs(math::turn(p.facing, direction(ball_in(1), ball_in(2)))) < 22.5f) high = false;
  d.high_frame = s.around.match.frame, d.ball_high = high;
  return high;
}

bool DribbleRules::takes_high_ball() {
  if (!ball_gets_high() || looked_for_trap) return false;
  if (order.long_touch) return missing(), false;   // the trap for a ball he lifts on purpose is another one (TrapOrder::kind 1)
  looked_for_trap = true;
  TrapOrder trap{.aim = math::wrapped_degrees(w.way), .pace_after = order.speed < 0.71f ? 3 : 4, .highest = ball_comes_to_him() ? 0.0f : order.highest};
  if (w.stops) trap = {.aim = direction(p.position, w.look_at)};
  if (!s.begins_trap || !(*s.begins_trap)(trap)) return false;
  result.leaves_for = kBallTrap;
  enter(DribbleStep::entering);   // the change of the action clears its step, and rules that go on in this frame see that
  return true;
}

bool DribbleRules::too_high(const Vec3& ball) const {
  if (ball.y > ball_height()) return true;
  const Vec3 now = ball_in(1);
  return level(now, p.position) < 0.8f && std::fabs(from_body(now).x) < 0.4f && now.y > body();
}

// By how much his speed may be bent to meet the ball, and whether the clip then does.
int32_t DribbleRules::judge(Plan& plan, DribbleSeries series, int32_t column, int32_t pace, bool changes, bool traps) const {
  const int32_t kind = static_cast<int32_t>(series);
  if (too_high(plan.ball)) return 8;

  const float from_start = ball_from_start(animation, plan.clip, plan.mirrored, 0, body()).x, from_him = ball_from_body(animation, plan.clip, plan.mirrored, 0, body()).x;
  const float swing = kmh_from(((from_start - from_him) - from_start) / static_cast<float>(touch_frame(plan.clip)), rate());
  float sideways = std::fabs(swing) + 4.0f, left = 4.0f, right = 4.0f;
  (swing < 0.0f ? left : right) = sideways;
  const float ahead = ahead_kmh(), kmh = s.around.kmh;
  const bool own_way = settled(series), runs = kind == 3 || kind == 4 || kind == 8, stops = kind == 5 || kind == 10;
  if (kmh < 5.0f || own_way) {
    sideways = std::max(11.0f, sideways);
    if (changes) left = left * 1.5f, right = right * 1.5f;
  } else {
    if (stops) left = left * 1.5f, right = right * 1.5f, sideways = d.pace == 2 || kmh > 22.0f ? 11.5f : 10.0f;
    if ((column < 3 || column > 14) && kmh < 16.0f) left = left + 3.0f, right = right + 3.0f, sideways = sideways + 2.0f;
    if (kind == 8) sideways = sideways + 2.0f;
    if (touch_frame(plan.clip, 0, plan.play_speed) != plan.frames) sideways = kind == 3 || kind == 4 ? 12.0f : kind == 8 ? 20.0f : sideways;
    if (changes) sideways = sideways * 1.2f, right = right * 1.2f, left = left * 1.2f;
  }

  const float sprints = kmh > 26.0f ? kmh < 30.0f ? 0.25f : 0.1f : 0.5f;
  const auto at_ease = [&](float v) {
    if (kmh <= 5.0f) return v;
    return straight(column) ? pace == 2 ? 1.0f : 1.5f : column == 10 || column == 7 ? 1.5f : v;
  };
  float faster = 2.0f;
  if (own_way || kmh < 5.0f) {
    faster = kmh < 5.0f ? 6.0f : kmh > 11.0f ? 1.0f : kmh > 8.0f ? 3.0f : 5.0f;
    if (changes) faster = faster + (kmh <= 11.0f ? 4.0f : 2.0f);
    if (traps) faster = 8.0f;
    if (kind == 0) faster = at_ease(faster);
  } else if (stops) {
    faster = 4.0f;
    if (pace == 1 && kmh > 13.5f) faster = kmh < 16.0f ? ((kmh - 16.0f) / -2.5f + (kmh - 16.0f) / -2.5f) + 2.0f : 2.0f;
    else if (d.pace == 2) faster = sprints;
  } else if (runs) {
    faster = kmh > 22.0f ? 0.5f : kmh > 19.0f ? 1.0f : kmh > 16.0f ? 1.5f : kmh > 11.0f ? 2.5f : 4.0f;
  } else if ((kind == 0 || kind == 9) && d.pace == 2) {
    faster = sprints;
    if (changes) faster = d.pace == pace ? faster + faster : faster * 8.0f;
    if (kind == 0 && faster > 0.5f) faster = at_ease(faster);
  } else if (kind == 0) {
    faster = at_ease(faster);
  }
  if (changes && d.pace != 2) faster = std::max(3.0f, faster);
  if (traps && kmh > 11.0f) faster = std::max(4.0f, faster);
  if (kind == 13) faster = 0.5f;

  float slower = 7.0f, backwards = faster;
  bool plain = true;   // the last rules apply
  if (stops) slower = d.pace == 2 || kmh > 22.0f ? 11.0f : 9.0f;
  else if (runs) slower = column <= 2 || column >= 15 ? 11.0f : 5.0f;
  else if (kind == 9) slower = straight(column) ? pace == 2 ? 0.25f : 0.5f : 2.0f;
  plain = kind == 0 && slower > 1.0f && kmh > 5.0f;
  if (changes) slower = slower * 1.5f;
  else if (plain) {
    if (plan.clip == 3452 || plan.clip == 3410) slower = 6.0f;
    else if (straight(column)) slower = pace < 2 ? 3.0f : 2.0f;
    else if (column < 3 || column > 14) slower = 11.0f;
  }
  if (changes) backwards = faster + faster;

  const auto held = [](float v) { return limited(v, 0.0f, 20.0f); };
  BallReach reach{.clip = plan.clip, .mirrored = plan.mirrored, .ball = plan.ball, .turn = turn_between(p.facing, plan.way), .frames = plan.frames,
                  .faster = held(faster), .backwards = held(backwards), .slower = held(slower), .to_left = held(left), .to_right = held(right), .sideways_slower = held(sideways),
                  .play_speed = plan.play_speed};
  if (!own_way) {
    // He leaves the step at a steady speed: his own, brought nearer to what the pace asks for.
    const float share = ability_share(static_cast<float>((s.abilities.dribbling + s.abilities.speed) / 2));
    float top = 26.0f - (2.0f - (share * share + share * share));
    if (kind == 4) top = plan.clip == 3903 ? (top + 22.0f) * 0.5f : 19.0f;
    top = straight(column) ? top : top * (column == 6 || column == 11 ? 0.86f : column == 7 || column == 10 ? 0.93f : 0.78f);
    if (kind == 13) plan.kmh = ahead > 16.0f ? 16.0f : std::max(8.0f, ahead);
    else if (pace == 2) plan.kmh = top > ahead ? ahead + 2.0f > top ? top : std::max(0.0f, ahead + 2.0f) : top;
    else if (ahead < 13.5f) plan.kmh = ahead + 2.0f > 13.5f ? 13.5f : std::max(0.0f, ahead + 2.0f);
    else plan.kmh = ahead - 2.0f > 16.0f ? 16.0f : std::max(13.5f, ahead - 2.0f);
    plan.steady = true;
    reach.steady_kmh = plan.kmh;
  }
  // How far off the ball may be: the clip's own values, or common ones.
  std::array<float, 6> own = animation.info.touches.at(plan.clip).margins;
  for (float& v : own) v = std::fabs(v);
  if (std::any_of(own.begin(), own.end(), [](float v) { return v != 0.0f; })) {
    if (plan.mirrored) std::swap(own[0], own[1]);
    const bool not_ahead = one_of(plan.clip, {588, 590, 593, 601, 702, 3410, 3452});
    reach.margins = BallReach::Margins{not_ahead ? 0.0f : own[4] * 0.01f, own[5] * 0.01f, own[1] * 0.01f, own[0] * 0.01f};
  } else if (plan.clip >= 1203 && plan.clip <= 1208) {
    const float share = ramp_up(ball_kmh(), 0.0f, 2.5f);
    reach.margins = BallReach::Margins{body() * 0.10868593f, share * 3.0f * 0.10868593f * body(), body() * 0.1630289f, body() * 0.1630289f};
  } else if (one_of(plan.clip, {532, 600, 3772, 3769, 3770, 950})) {
    reach.margins = BallReach::Margins{body() * 0.1630289f, 0.0f, body() * 0.1630289f, body() * 0.1630289f};
  } else {
    reach.margins = BallReach::Margins{body() * 0.21737187f, body() * 0.21737187f, body() * 0.1630289f, body() * 0.1630289f};
  }
  const ReachResult r = reach_ball(reach, {p.position, p.facing, last_step() - glide_extra().value_or(Vec3{}), body(), rate()}, animation);
  plan.place = r.place, plan.reaches = r.reaches;
  return r.reaches ? 0 : r.reason;
}

// The step begins: its clip, the way over the pitch to the place of the touch and the turn of the body.
void DribbleRules::begin(const Plan& plan, float way, int32_t column, float turn, float from, int32_t pace, bool any_side, bool swapped) {
  const float facing = keep_step(plan, way, column, turn, from, pace, any_side, swapped);
  d.asked_way = d.goal_way;
  const int32_t n = static_cast<int32_t>(static_cast<float>(touch_frame(plan.clip) - plan.start) / d.play_speed + 0.5f);
  const bool own_way = settled(d.series);

  BodyOrder::Glide glide{.to = plan.place, .frames = n + 1, .first = last_step()};
  if (plan.steady) {
    const Vec3 step = last_step();
    const float length = std::sqrt(step.x * step.x + step.y * step.y + step.z * step.z), speed = per_frame(plan.kmh, rate());
    glide.last = length != 0.0f ? Vec3{speed * (step.x / length), speed * (step.y / length), speed * (step.z / length)} : Vec3{};
    if (!own_way) {
      const bool fast = d.series == DribbleSeries::speeding_up || d.series == DribbleSeries::speeding_up_2 || d.pace == 2;
      float most = 12.0f, least = 4.0f;
      if (straight(column)) { if (fast) most = pace == 2 && d.pace == 2 ? 30.0f : 8.0f; }
      else if (!fast || column < 5 || column > 12) most = 6.0f, least = 2.0f;
      glide.settle = frames(most);
      if (const int32_t rest = blend_out(plan.clip, d.play_speed) - touch_frame(plan.clip, 0, d.play_speed); rest <= glide.settle) glide.settle = std::max(rest, frames(least));
    }
    if (d.series == DribbleSeries::halt) glide.settle = 0;
  } else {
    glide.last = math::turned(step_at_touch(animation, plan.clip, plan.mirrored, 0, d.play_speed, body(), rate()), plan.way);
  }
  result.glide = glide;

  // The crossfade: shorter for a short step, longer when the body stands across.
  float seconds = static_cast<float>(n) / rate(), fade = 0.23333333f, least = 0.1f;
  if (n > frames(10.0f)) seconds = seconds + 2.0f / rate();
  if (s.around.head.y <= 1.235f * body()) fade = std::min(fade, seconds), least = 0.13333334f;
  finish_step(plan, facing, seconds, angle(p.facing, plan.way) > 45.0f, fade, least);
  d.touch_place = any_side ? plan.ball : plan.place;
}

// What he keeps of a step that begins. Returns his front after it.
float DribbleRules::keep_step(const Plan& plan, float way, int32_t column, float turn, float from, int32_t pace, bool any_side, bool swapped) {
  d.begun_with_manner = !any_side && order.manner == 1;
  d.touched = 3, d.next_pace = static_cast<int8_t>(pace), d.turn_class = static_cast<int8_t>(column);
  d.goal_way = math::wrapped_degrees(way), d.meant_way = way;
  d.way = from, d.swapped = swapped;
  d.turn = straight(column) ? turn : rest_of_turn(plan.clip, plan.mirrored, turn, any_side);
  const anim::Touch touch = animation.info.touches.at(plan.clip);
  float facing = (plan.mirrored ? -touch.body_angle : touch.body_angle) + plan.way;
  if (facing > 360.0f) facing = facing - 360.0f;
  else if (facing < -360.0f) facing = facing + 360.0f;
  d.step_way = plan.way;
  return facing;
}

// The turn of his body in a step, its crossfade and the lead of his feet; the end of 0x1407C2AE0 and 0x1407C3690. `seconds`: until the touch.
void DribbleRules::finish_step(const Plan& plan, float facing, float seconds, bool across_way, float fade, float least) {
  const int32_t meets = touch_frame(plan.clip), n = static_cast<int32_t>(static_cast<float>(meets - plan.start) / d.play_speed + 0.5f);
  const int32_t turns = turn_from(plan.clip);
  d.new_facing = facing, d.spin_at = -1;
  if (plan.start + 1 >= turns || meets <= turns) {
    result.spin = BodyOrder::Spin{facing, n + 1};
  } else {
    d.spin_at = static_cast<int8_t>(turns);
    const int32_t part = static_cast<int32_t>(static_cast<float>(turns - plan.start + 1) / d.play_speed + 0.5f);
    const float side = turn_between(p.facing, plan.way + d.turn);
    result.spin = BodyOrder::Spin{side / static_cast<float>(n) * static_cast<float>(part) + p.facing, part + 1};
  }

  const float across = std::fabs(math::turn(p.facing, p.body_facing));
  if (across > 45.0f || across_way) fade = std::min(0.26666668f, seconds);
  else if (across > 33.75f) fade = std::min(0.2f, seconds);
  else if (across > 22.5f) least = 0.13333334f;
  if (seconds <= fade) fade = std::max(least, seconds);
  start({plan.clip, plan.mirrored, fade, d.play_speed, static_cast<float>(plan.start) / rate()});
  result.touch = 0;
  result.kick.reset();   // a touch in the frame in which a step begins does nothing to the ball (0x14058F0F0)
  lead_feet(plan, facing);
  d.way_before_step = p.facing;
}

void DribbleRules::lead_feet(const Plan& plan, float facing) {
  FeetOrder& feet = result.feet = {.stands = FeetOrder::Stand{math::wrapped_degrees(facing), FeetOrder::Stand::Turn::with_clip_and_rest}, .lets_go = true};
  const anim::Touch touch = animation.info.touches.at(plan.clip);
  const int32_t reaches = reach_from(touch), meets = touch_frame(plan.clip);
  if (touch.reach_to == 0 || reaches <= 0 || meets <= reaches) return;
  feet.meets = {.ball = plan.ball, .facing = math::wrapped_degrees(plan.way), .takes_spot = true};
  if (meets - 4 < plan.start) feet.starts = {.at = static_cast<float>(plan.start) / rate()};
}

DribbleConstants decode_dribble_constants(std::span<const uint8_t> section) {
  SectionReader read(section);
  DribbleConstants c;
  int32_t flags = 0;
  read.read(flags), read.read(c.most_sprinting), read.read(c.most_running), read.read(c.most_close);
  read.skip(6);
  read.part().read_flags(c.checks_steps);
  read.skip(2);
  SectionReader close = read.part();
  close.read_flags(c.always_steps_close, c.steps_close), close.read(c.close_metres);
  return c;
}

DribbleResult dribble(const DribbleOrder& order, DribbleMemory& memory, const PlayerMovement& motion, const DribbleSituation& situation, MatchRandom& random) {
  DribbleRules rules(order, memory, motion, situation, random);
  rules.frame();
  return rules.result;
}

int32_t dribble_class(DribbleStep step, const PlayerMovement& motion, const anim::AnimationData& animation, int32_t clip_frames, int32_t touch_frame, float kmh, float rate) {
  switch (static_cast<int32_t>(step)) {
    case 1: case 2: case 11: case 18: return 1;
    case 3: case 13: case 21: return 2;
    case 10: return 5;
    case 9: {
      const bool turned = clip_frames > anim::match_frames(animation.info.turns.at(motion.clip).from, 1.0f, rate);
      const float off = std::fabs(math::turn(motion.facing, math::direction_degrees(motion.position - motion.position_before)));
      return clip_frames >= touch_frame || (turned && (off >= 22.5f || kmh <= 11.0f)) ? 5 : 3;
    }
    default: return 3;
  }
}

bool may_kick_out_of_dribble(DribbleStep step, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate) {
  const auto frames = [&](int32_t of_60) { return static_cast<int32_t>(rate * static_cast<float>(of_60) / 60.0f + 0.5f); };
  const auto frame_of = [&](int32_t of_30) { return anim::match_frames(of_30, 1.0f, rate); };
  const auto cancels = animation.info.cancels.of(clip);
  const int32_t out = frame_of(animation.info.ends.at(clip).blend_out), touch = frames(20);
  const int32_t leave = cancels.empty() ? out : frame_of(cancels.back().frame);
  const bool over = clip_frames >= leave && leave > 0;
  switch (step) {
    case DribbleStep::first_step: case DribbleStep::stepping: case DribbleStep::changed_step: case DribbleStep::faster_step: case DribbleStep::close_step: case DribbleStep::after_check:
    case DribbleStep::after_slow_check: case DribbleStep::step_24:
      if (!over) return clip_frames < touch;
      return !(one_of(clip, {550, 545}) && static_cast<float>(out - leave) * 30.0f / 100.0f + static_cast<float>(leave) > static_cast<float>(clip_frames) && clip_frames >= touch);
    case DribbleStep::stopping_ball: {
      const anim::BodyTurn turn = animation.info.turns.at(clip);
      int32_t from = frame_of(turn.from);
      if (from <= touch - frames(4)) from = std::max((from + touch) / 2, 0);
      return over || ((clip_frames <= from || turn.angle == 0) && clip_frames < touch);
    }
    case DribbleStep::catching_up:
      if (one_of(clip, {3056, 3082, 3091})) return clip_frames >= out;
      if (one_of(clip, {2247, 2251, 2895, 3045, 3047, 3049, 3080, 3087})) return clip_frames >= (cancels.empty() ? out : frame_of(cancels.front().frame));
      if (one_of(clip, {3081, 3085, 3086, 3089, 3090})) return clip_frames >= leave;
      return true;
    default: return true;
  }
}

bool may_duel_out_of_dribble(DribbleStep step, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate) {
  if (step != DribbleStep::stopping_ball) return may_kick_out_of_dribble(step, animation, clip, clip_frames, rate);
  const auto cancels = animation.info.cancels.of(clip);
  const int32_t leave = anim::match_frames(cancels.empty() ? animation.info.ends.at(clip).blend_out : cancels.back().frame, 1.0f, rate);
  return clip_frames >= leave && leave > 0;
}

bool may_be_surprised_in_dribble(DribbleStep step, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate) {
  if (!may_kick_out_of_dribble(step, animation, clip, clip_frames, rate)) return false;
  const bool steps = one_of(static_cast<int32_t>(step), {static_cast<int32_t>(DribbleStep::first_step), static_cast<int32_t>(DribbleStep::stepping), static_cast<int32_t>(DribbleStep::changed_step),
                                                         static_cast<int32_t>(DribbleStep::faster_step), 12, 20, 21, 24});
  const auto cancels = animation.info.cancels.of(clip);
  const int32_t leave = anim::match_frames(cancels.empty() ? animation.info.ends.at(clip).blend_out : cancels.back().frame, 1.0f, rate);
  return !steps || clip_frames < frames_of(14, rate) || (clip_frames >= leave && leave > 0);
}

bool may_dodge_out_of_dribble(const DribbleMemory& d, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float rate) {
  const bool steps = one_of(static_cast<int32_t>(d.step), {static_cast<int32_t>(DribbleStep::first_step), static_cast<int32_t>(DribbleStep::stepping), static_cast<int32_t>(DribbleStep::changed_step),
                                                           static_cast<int32_t>(DribbleStep::faster_step), 12, 20, 21, 24});
  return may_kick_out_of_dribble(d.step, animation, clip, clip_frames, rate) || (steps && d.series != DribbleSeries::dodge && clip_frames > frames_of(20, rate));
}

int32_t speed_class_after(const DribbleMemory& d, const anim::AnimationData& animation, int32_t clip, int32_t clip_frames, float kmh, float rate) {
  const bool touched = clip_frames >= anim::match_frames(animation.info.touches.at(clip, 0).frame, 1.0f, rate);
  switch (d.step) {
    case DribbleStep::stopping_ball: return !touched && kmh > 8.0f ? 3 : 0;
    case DribbleStep::waiting: case DribbleStep::waiting_2: case DribbleStep::turning_to_point: case DribbleStep::received: case DribbleStep::stopping_turn: return 0;
    case DribbleStep::first_step:
      if (!touched) return 0;
      break;
    default: break;
  }
  return d.pace == 1 ? 3 : d.pace == 2 ? 4 : 2;
}

}  // namespace pes::match
