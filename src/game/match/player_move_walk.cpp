// Steps in any direction while the player looks elsewhere, and the two phases between them and a run.
#include <cmath>

#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

// How fast he is by what he covers: a jog from `jogs` km/h on.
void MoveRules::judge_speed(float kmh, float jogs) {
  if (kmh >= 13.5f) m.now.speed_class = 2, m.now.speed = 16.0f;
  else if (kmh >= jogs) m.now.speed_class = 1, m.now.speed = 11.0f;
  else m.now.speed_class = 0, m.now.speed = 5.0f;
}

void MoveRules::pace_towards(float wanted) {
  constexpr float kStep = 0.05f;
  if (m.pace <= wanted) m.pace = m.pace + kStep <= wanted ? std::max(0.0f, m.pace + kStep) : wanted;
  else m.pace = limited(m.pace - kStep, wanted, highest_pace(s.runner));
}

float MoveRules::turn_each_frame(float seconds) const {
  const float frames = rate() * seconds;
  return frames != 0.0f ? m.turn_rest / frames : 0.0f;
}

// Whether turning the body to `to` leaves the look point in view: it is ahead, far behind, or comes nearer.
bool MoveRules::keeps_look(float to, float ahead, float behind) const {
  const float away = std::fabs(turn_between(to_look, to));
  return away < ahead || away > behind || same_side(turn_between(to_look, facing), turn_between(to, facing)) || !look_elsewhere;
}

bool MoveRules::must_turn(bool early) const {
  if (m.now.speed_class > -1 && want == -1) return true;
  const float size = std::fabs(turn);
  if (early) {
    if (size > 45.0f && std::fabs(turn_between(direction(p.position, order.target), math::direction_degrees(last_step()))) > 67.5f) return true;
    if (m.clip_time < m.fade) return false;
  }
  const bool slow = m.now.speed_class < 1;
  switch (turn_index) {
    case 0: case 5: return false;
    case 1: case 6: return size > 11.25f && (slow ? 0.2f : 0.4f) > route_distance;
    case 2: case 7: return (slow ? 0.4f : 0.7f) > route_distance || std::fabs(look_side) > 90.0f;
    default: return true;
  }
}

// Small steps that keep the height of his team's last line.
bool MoveRules::step_along_the_line() {
  if (one_of(order.kind, {1, 5, 54, 61}) || !s.team_defends || s.player > 21 || m.now.speed_class == 3 || want != 0 || !look_elsewhere || style > 2) return false;
  const float kmh = last_kmh(), x = s.attack_side * p.position.x, line = s.attack_side * s.last_line;
  if (kmh >= 16.0f || (std::fabs(turn) >= 22.5f && kmh >= 2.5f) || std::fabs(look_side) >= 22.5f || std::fabs(turn_between(to_target, s.own_goal)) >= 67.5f) return false;
  if (x <= line - 1.8f || line + 1.0f <= x) return false;
  const int32_t index = direction_index(turn_between(to_look, to_target)), column = kDirectionColumn[static_cast<size_t>(index)];
  if (straight_back(column)) return false;
  m.foot = kWalkFoot[static_cast<size_t>(index)];
  m.before.speed_class = m.now.speed_class, m.before.speed = want_kmh, m.before.direction = m.now.direction;
  m.now.direction = index, m.now.style = style;
  start(choice(1334, column), 0, 0.15f, 1.0f, 0.0f);
  m.time = 0.0f, m.limit = 0.15f;
  m.goal = to_target;
  enter(MoveState::along_the_line);
  end_spin();
  return true;
}

// Goes on with the same steps and lets the body follow the way.
void MoveRules::walk_on() {
  end_spin();
  const float most = 180.0f / rate(), to = math::wrapped_degrees(facing + limited(turn_between(running, to_target), -most, most));
  if (keeps_look(to, 22.5f, 135.0f)) result.facing = to;
}

// He need not look elsewhere any more: the steps become a run.
void MoveRules::walk_into_run(float way) {
  if (std::fabs(way) < 45.0f && std::fabs(turn) > 45.0f && turns_sharply()) return turn_run();
  m.turn_rest = limited(target_side, -112.5f, 112.5f);
  m.goal = m.turn_rest + facing;
  const int32_t speed = want > 0 ? std::max(1, m.now.speed_class) : m.now.speed_class;
  const float kmh = want_kmh > 5.0f ? std::max(11.0f, m.now.speed) : m.now.speed;
  m.pace = pace_for(order.exact, speed, kmh);
  const float bend = std::fabs(turn) + math::ramp_up(std::fabs(target_side), 90.0f, 135.0f) * 22.5f;
  if (m.pace > 0.35000002f) m.pace = m.pace - math::ramp_up(bend, 22.5f, 67.5f) * 0.25f;
  m.pace = limited(m.pace, 0.0f, highest_pace(s.runner));
  m.foot = kWalkFoot[static_cast<size_t>(target_index)];
  const RunSet set = run_set(false);
  m.run_set = set;
  m.time = m.clip_time = 0.0f;
  m.limit = m.fade = 0.26666668f;
  want = limited(want, 0, 3);
  bool mirrored = m.foot != 0;
  if (set == RunSet::sideways_mirrored || set == RunSet::sideways_low_mirrored || set == RunSet::sideways_sprint_mirrored) mirrored = true;
  else if (set == RunSet::sideways || set == RunSet::sideways_low || set == RunSet::sideways_sprint) mirrored = false;
  result.clip = ClipStart{kRunClips[static_cast<size_t>(set)][static_cast<size_t>(want)], mirrored, 0.26666668f, 1.0f, 0.0f, 0, set, 0.0f};
  m.now.style = style, m.now.direction = 0;
  enter(MoveState::turning_into_run);
  end_spin();
}

// The seconds at which a clip of steps is entered so that the foot that is down stays down.
float MoveRules::same_foot_seconds(anim::Choice clip) const {
  const int32_t foot = last_foot();
  for (const anim::Step& step : s.animation.info.steps.of(clip.clip)) {
    if ((clip.mirrored ? (step.foot + 2) % 4 : step.foot) == foot) return static_cast<float>(anim::match_frames(step.frame, 1.0f, rate()) + 1) / rate();
  }
  return entry_seconds(clip.clip);
}

void MoveRules::walking() {
  // Slowed down from a jog: the slow steps count as begun after a part of the crossfade only.
  bool settled = true;
  if (m.now.speed_class == 0 && m.before.speed_class == 1 && m.fade > 0.0f) {
    settled = false;
    if (m.clip_time > m.fade * (style == 7 ? 0.4f : 0.6f)) m.now.speed = m.before.speed, m.now.speed_class = 1, m.fade = 0.0f;
  }
  const bool slow_keeper = m.now.speed_class < 1 && keeper_style() && want < 2 && m.before.speed_class == m.now.speed_class;
  const float kmh = last_kmh();
  int32_t speed = limited(want, 0, 2);
  if ((p.state_before == MoveState::other_side_steps || p.state_before == MoveState::run_to_side_steps) && m.time < 0.1f) speed = limited(m.now.speed_class, 0, 2);
  if (speed != m.now.speed_class) speed = speed <= m.now.speed_class ? m.now.speed_class - 1 : m.now.speed_class + 1;
  float v = limited(want_kmh, 5.0f, 16.0f) * 0.5f + m.now.speed * 0.5f;
  if (order.quick_start_3 && m.now.speed_class < 3 && !look_elsewhere && kmh < 16.0f) return start_moving(false);
  if (side_to_run() || step_along_the_line()) return;

  const float look = turn_between(to_look, to_target), looks = std::fabs(look), size = std::fabs(turn), ahead = std::fabs(target_side), looks_at = std::fabs(look_side);
  if (m.now.speed_class < 2 && (size > 33.75f || (m.now.speed_class < 1 && ahead > 22.5f && ahead < 135.0f)) && want > 1 && !look_elsewhere) return start_moving(false);
  if (must_turn(slow_keeper)) {
    if (m.now.speed_class == 1 && kmh < 5.0f) m.now.speed_class = 0, m.now.speed = 5.0f;
    return stop_steps();
  }

  // The direction of the steps relative to the body, first by the way he shall go...
  const auto angle = [](int32_t i) { return kDirectionAngle[static_cast<size_t>(i)]; };
  const int32_t now = m.now.direction;
  float bend = limited(turn_between(math::wrapped_degrees(angle(now) + p.facing), to_target), -90.0f, 90.0f);
  bool bends = false, sharp_bend = false, swapped = false;
  if (bend * bend > 1139.0625f) {
    bends = true;
    if (bend * bend >= 8100.0f && speed > 1) speed = limited(speed - 1, 0, 1), v = limited(v, 5.0f, 11.0f), sharp_bend = true;
  } else {
    bend = 0.0f;
  }
  int32_t index = direction_index(math::turn(0.0f, angle(now) + bend));
  if (!(std::fabs(bend) > 0.0f)) {  // straight on and straight back exist to both sides: the one of the look point
    if (now == 0 || now == 5) index = looks < 5.625f ? now : now != 0 ? (look > 0.0f ? 0 : 5) : (look < 0.0f ? 5 : 0);
    else if (now == 4 || now == 9) index = looks > 174.375f ? now : now == 4 ? (look < 0.0f ? 9 : 4) : (look > 0.0f ? 4 : 9);
    swapped = (now == 0 || now == 5 || now == 4 || now == 9) && index != now;
  }

  // ... then by the body, which shall not turn further than this from the look point.
  const float side = turn_between(math::wrapped_degrees(p.facing + angle(index)), to_target);
  const auto ball = [&] { return direction(p.position, ball_in(frames(20.0f))); };
  float off;
  if (look_elsewhere) {
    off = turn_between(side + facing, to_look);
    if (std::fabs(off) > 175.0f) off = turn_between(side + facing, turned_towards(to_look, ball(), 5.0f));
  } else {
    off = target_side;
    if (std::fabs(off) > 175.0f) {
      const auto other_side = [&](float to, float least) { return std::fabs(to) > least && !same_side(off, to); };
      if (other_side(look_side, 168.75f) || other_side(math::turn(math::wrapped_degrees(facing), ball()), 22.5f)) off = off <= 0.0f ? 180.0f : -180.0f;
    }
  }
  const bool narrow = (m.now.speed_class < 2 && keeper_style() && order.kind != 5) || sharp_bend || ((now == 1 || now == 8) && off > 0.0f) || ((now == 3 || now == 6) && off < 0.0f) ||
                      ((index == 0 || index == 4) && off < 0.0f) || ((index == 5 || index == 9) && off > 0.0f);
  const float most = narrow ? 45.0f : 67.5f, least = one_of(index, {0, 4, 5, 9}) ? 16.875f : 28.125f;
  off = limited(off, -most, most);
  if (least * least < off * off) index = direction_index(math::turn(0.0f, angle(index) - off)), swapped = true;
  if (style == 7) index = now == 8 && index == 3 ? 4 : now == 3 && index == 8 ? 9 : index;

  const float rest = turn_between(facing, to_target - angle(index)), way = turn_between(facing, running);
  const bool same = m.now.speed_class == speed && m.now.style == style && (speed != 0 || style != 3 || m.time <= static_cast<float>(blend_out(p.clip)) / rate());
  const bool changes = settled && !same;
  if (!look_elsewhere && (std::fabs(turn + way) <= 112.5f || (size < 67.5f && std::fabs(way) <= 90.0f))) return walk_into_run(way);
  if (!swapped && !bends && !changes) return walk_on();
  if (m.now.speed_class >= 0 && (speed > 2 || (speed > 1 && !keeper_style())) && !look_elsewhere && one_of(now, {3, 4, 8, 9}) && ahead > 112.5f &&
      math::ramp_up(target_distance, 2.0f, 5.0f) * 22.5f + 45.0f > std::fabs(turn_between(running, to_target))) {
    return turn_out_of_back_steps(rest);
  }
  if (!(m.time >= m.limit * 0.25f)) return walk_on();
  if (!look_elsewhere && m.now.speed_class > 0) style = 3;
  change_steps({index, speed, v, rest, swapped, bends, changes});
}

// He walks backwards and shall run the other way: one clip turns him.
void MoveRules::turn_out_of_back_steps(float rest) {
  m.turn_rest = rest;
  m.goal = to_target;
  const float look = turn_between(p.facing, to_look), ball = turn_between(p.facing, direction(p.position, ball_in(frames(20.0f)))), ahead = std::fabs(target_side);
  const bool pressed = ball_is_held() && own_ball_opponent();
  const float least = pressed ? 11.25f : 33.75f, back = pressed ? 140.625f : 146.25f;
  float side = ahead <= 168.75f ? target_side : ball;
  if (ahead > back) side = std::fabs(ball) > least ? ball : std::fabs(look) > 22.5f ? look : side;
  const bool other = side < 0.0f;
  m.foot = other;
  start({choice(m.now.direction == 3 || m.now.direction == 8 ? 1593 : 1585, other ? 8 : 9).clip, other}, 0, 0.16666667f, step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers)), 0.0f);
  const int32_t speed = limited(want, 0, 2);
  const float kmh = limited(want_kmh, 5.0f, 16.0f);
  m.pace = limited(pace_for(order.exact, speed, kmh), 0.0f, highest_pace(s.runner));
  m.before = {m.before.exact, m.now.speed, m.before.style, m.now.speed_class, m.now.direction};
  m.now = {m.now.exact, kmh, style, speed, 0};
  enter(MoveState::walk_to_run);
  end_spin();
}

// Other steps: another direction, speed or manner.
void MoveRules::change_steps(const Steps& to) {
  const int32_t column = kDirectionColumn[static_cast<size_t>(to.index)];
  int32_t row = kWalkRows[static_cast<size_t>(to.speed)][static_cast<size_t>(style)];
  const bool calm = order.kind == 5 && to.speed == 0 && (style == 2 || style == 3);
  if (straight_back(column) && row == 1338) row = random.chance(50) ? 1339 : 1338;
  else if (straight_back(column) && row == 1346) row = random.chance(20) ? 1347 : 1346;
  else if (row == 1326 && (to.swapped || to.bends || random.chance(50))) row = 1328;
  if (calm) row = 1328;
  const anim::Choice clip = choice(row, column);
  if (clip.clip == p.clip && clip.mirrored == p.mirrored) {
    m.now.speed = to.kmh, m.now.speed_class = to.speed;
    return walk_on();
  }
  const float looks_at = std::fabs(look_side);
  float fade = 0.16666667f;
  if (((to.changes || to.bends) && !to.swapped) || (looks_at < 11.25f && look_elsewhere)) fade = 0.13333334f;
  else if (looks_at > 67.5f) fade = 0.2f;
  m.turn_rest = to.rest;
  m.goal = to_target;
  m.foot = kWalkFoot[static_cast<size_t>(to.index)];
  float play = start_playback_speed(s.runner.body);
  if (style == 4 && target_distance < 1.5f) play = limited(math::ramp_up(target_distance, 0.2f, 1.5f) * play, 0.8f, 1.5f);
  const bool by_foot = one_of(column, {0, 2, 4, 13, 15, 17});
  if (clip.mirrored != p.mirrored || to.swapped || to.bends || !to.changes || by_foot) start(clip, 0, fade, play, by_foot ? same_foot_seconds(clip) : entry_seconds(clip.clip));
  else start(clip, 2, fade, play, 0.0f);
  m.time = 0.0f;
  m.limit = look_elsewhere ? 0.0f : fade;
  pace_towards(pace_for(order.exact, to.speed, to.kmh));
  m.before = {m.before.exact, m.now.speed, m.before.style, m.now.speed_class, m.now.direction};
  m.now = {m.now.exact, to.kmh, style, to.speed, to.index};
  enter(MoveState::changing_walk);
  end_spin();
}

void MoveRules::changing_walk() {
  if (m.fade == 0.0f) {
    m.change_way = m.change_seconds = 0.0f;
  } else {
    m.change_seconds = m.fade - m.fade * std::min(1.0f, m.clip_time / m.fade);
    m.change_way = m.change_seconds * speed_of_pace(limited(m.pace, 0.0f, 0.5f), s.runner.body);
  }
  const float bend = turn_between(m.goal, to_target), bent = std::fabs(bend), size = std::fabs(turn);
  const bool same_direction = m.now.direction == m.before.direction, slantwise = m.now.direction != 0 && m.now.direction != 5;
  if (look_elsewhere && want < 3 && bent > 22.5f && same_direction) {
    const float kmh = last_kmh();
    if (std::fabs(turn_between(facing, math::direction_degrees(last_step()))) >= 45.0f) {
      judge_speed(kmh, 8.0f);
      if (side_to_run()) return;
    } else {
      const float top = highest_pace(s.runner);
      m.pace = kmh < 8.0f ? 0.15f : kmh < 13.5f ? 0.3f : kmh > 22.0f ? top : 0.6f;
      m.now.speed_class = m.pace < 0.29000002f ? 0 : m.pace < 0.59000003f ? 1 : m.pace < 0.7f ? 2 : 3;
      m.now.speed = speed_of_pace(m.pace, s.runner.body) * 3.6f;
      if (run_to_side((top - 0.6f) * 0.5f)) return;
    }
  }
  if (order.quick_start_3 && m.now.speed_class < 2 && !look_elsewhere && last_kmh() < 16.0f) return start_moving(false);
  if (!look_elsewhere && want > 1 && m.now.speed_class > 0) {
    judge_speed(last_kmh(), 8.0f);
    if (side_to_run()) return;
  }
  if (m.clip_time >= m.fade * 0.5f && (m.now.speed_class < 1 || (m.now.speed_class < 2 && size > 67.5f)) && want > 1 && !look_elsewhere) return start_moving(false);
  if (want == 3 && !look_elsewhere && m.now.speed_class < 2 && std::fabs(turn_between(facing, running)) < 45.0f) {
    if (speed_up()) return;
    if (last_kmh() < 11.0f) return start_moving(false);
  }

  const bool stands = m.now.speed_class > -1 && want == -1;
  const bool other_way = bent > math::ramp_up(route_distance, 1.5f, 4.0f) * 22.5f + 45.0f && size > 22.5f && m.fade * 0.7f >= m.clip_time;
  const float each = turn_each_frame(m.fade);
  if ((stands || other_way) && !(style == 4 && m.clip_time < 0.15f)) {
    m.turn_rest = each;
    m.goal = std::max(0.0f, m.fade - m.clip_time);
    keep_old_gait();
    return stop_steps();
  }
  float to = math::wrapped_degrees(each + p.facing);
  result.facing = to;
  if (m.clip_time >= m.fade * (same_direction ? 0.2f : 0.7f) && bent > 5.625f) {
    const float most = (same_direction ? 90.0f : 60.0f) / rate();
    to = math::wrapped_degrees(to + limited(bend, -most, most));
    if (keeps_look(to, 67.5f, 135.0f)) result.facing = to;
  }
  const bool again = same_direction && slantwise && want > 1;
  const bool over = m.clip_time >= m.fade || (m.clip_time >= m.fade * 0.2f && !look_elsewhere && again) ||
                    (look_elsewhere && again && m.now.speed_class < 1 && std::fabs(look_side) < 45.0f && size < 45.0f);
  if (over && m.time >= m.limit) {
    m.limit = m.fade * 0.4f <= m.clip_time ? 0.0f : 0.1f;
    m.time = m.clip_time = m.fade = 0.0f;
    enter(MoveState::walking);
  }
}

// Early in a crossfade he still moves as before it.
void MoveRules::keep_old_gait() {
  if (m.fade * (m.now.speed_class >= m.before.speed_class ? 0.7f : 0.3f) > m.clip_time) m.now.speed_class = m.before.speed_class, m.now.speed = m.before.speed;
}

void MoveRules::turning_into_run() {
  const float each = turn_each_frame(m.limit);
  float bend = turn_between(m.goal, to_target);
  const float off = turn_between(p.facing, to_target);
  if ((want != -1 || !look_elsewhere) && (bend * bend <= 8100.0f || off * off <= 2025.0f)) {
    if (want > 1 && !look_elsewhere && m.now.speed_class < 1) {
      if (want <= 2 || std::fabs(turn_between(facing, running)) >= 22.5f || std::fabs(target_side) >= 22.5f || !speed_up()) start_moving(false);
      return;
    }
    float to = math::wrapped_degrees(p.facing + each);
    const float most = 270.0f / rate();
    if (most * most > each * each && bend * bend > 31.640625f) {
      const float left = rate() * (m.fade - m.clip_time);
      if (left != 0.0f) bend = bend / left;
      const float more = most - std::fabs(each), by = limited(bend, -more, more);
      to = math::wrapped_degrees(to + by);
      m.goal = by + m.goal;
    }
    result.facing = to;
    if (m.clip_time >= m.fade) {
      m.time = m.limit = m.clip_time = m.fade = 0.0f;
      m.now.direction = 0, m.now.style = style;
      enter(MoveState::running);
      end_spin();
    }
    return;
  }
  if (want != -1 && std::fabs(turn_between(facing, math::direction_degrees(last_step()))) < 11.25f) {
    judge_speed(last_kmh(), 5.0f);
    if (!look_elsewhere) return turn_run();
    if (run_to_side((highest_pace(s.runner) - 0.6f) * 0.5f)) return;
  }
  m.turn_rest = each;
  m.goal = std::max(0.0f, m.limit - m.time);
  stop_steps();
}

void MoveRules::running_into_walk() {
  const float each = turn_each_frame(m.fade);
  pace_towards(pace_for(order.exact, want, want_kmh));
  const float bend = turn_between(m.goal, to_target), moves = m.fade * 0.25f > m.clip_time ? facing : math::direction_degrees(last_step()), off = turn_between(moves, to_target);
  if (want != -1 && bend * bend <= 8100.0f && off * off <= 12656.25f) {
    float to = math::wrapped_degrees(each + p.facing);
    if (m.clip_time >= m.fade * 0.7f && bend * bend > 31.640625f) {
      const float most = 22.5f / rate();
      to = math::wrapped_degrees(to + limited(bend, -most, most));
    }
    result.facing = to;
    if (m.clip_time >= m.fade || (m.clip_time >= m.fade * 0.75f && look_elsewhere && want < m.now.speed_class)) {
      m.time = m.limit = m.clip_time = m.fade = 0.0f;
      m.now.style = style;
      enter(MoveState::walking);
      end_spin();
    }
    return;
  }
  m.turn_rest = each;
  m.goal = std::max(0.0f, m.fade - m.clip_time);
  keep_old_gait();
  if (std::fabs(turn_between(p.facing, running)) >= 22.5f || (m.now.speed_class <= 0 && want == -1)) stop_steps();
  else if (want == -1 || target_distance < 1.0f) stop_run();
  else turn_run();
}

void MoveRules::stepping_along_the_line() {
  m.now.speed_class = -1, m.now.speed = 0.0f;
  const auto leaves = s.animation.info.cancels.of(p.clip);
  const auto leave = [&](size_t n) { return anim::match_frames(leaves[n].frame, 1.0f, rate()); };
  const int32_t out = blend_out(p.clip), end = leaves.empty() ? out : std::max(out, leave(leaves.size() - 1)), second = leaves.size() > 1 ? leave(1) : out;
  const float size = std::fabs(turn);
  const bool to_pass = s.gets_pass && size < 90.0f && !look_elsewhere && want > 2;
  if (s.clip_frames < end && order.kind != 5 && !to_pass && !s.runs_on && s.team_defends) {
    if (s.clip_frames < second) return;
    if ((size <= 67.5f || target_distance <= 1.0f) && want <= 0 && std::fabs(look_side) <= 90.0f) return;
  }
  if (may_start()) {
    if (std::fabs(turn_between(facing, running)) > 67.5f) {
      m.now.speed_class = 0, m.now.speed = 5.0f;
      if (side_to_run()) return;
    }
    m.now.speed_class = -1, m.now.speed = 0.0f;
    return start_moving(false);
  }
  m.limit = 0.0f, m.fade = 0.2f;
  start_standing(style < 8 ? standing_row() : 1441, 0.2f);
  m.now.style = style;
  enter(MoveState::standing);
  end_spin();
}

// A slip or a fall in a sharp turn: the clip turns the body, then he runs on.
void MoveRules::falling() {
  const float play = p.play_speed < 0.85f ? 1.0f : p.play_speed;
  const anim::BodyTurn body = s.animation.info.turns.at(p.clip);
  const int32_t from = anim::match_frames(body.from, 1.0f, rate()), to = anim::match_frames(body.to, 1.0f, rate()), now = s.clip_frames;
  if (!p.spins && now >= from && now < (from + 2 * to) / 3) {
    const int32_t left = static_cast<int32_t>(static_cast<float>(to - now) / play + 0.5f);
    float goal = m.goal;
    if (std::fabs(turn_between(goal, to_target)) < 90.0f) goal = turned_towards(goal, to_target, 11.25f);
    const float side = turn_between(facing, goal), angle = static_cast<float>(p.mirrored ? -body.angle : body.angle);
    if (std::fabs(side) / static_cast<float>(left) < 45.0f) {
      result.spin = MoveResult::Spin{goal, left, std::fabs(angle) > 90.0f && !same_side(angle, side) && std::fabs(side) > 22.5f};
      m.goal = goal;
      result.way = goal;
    }
  }
  if (now >= to) {
    end_spin();
    const float side = turn_between(p.facing, to_target);
    if (std::fabs(side) < 90.0f) {
      const float most = (m.now.speed_class < 3 ? 180.0f : 135.0f) / rate();
      result.facing = result.way = math::wrapped_degrees(math::wrapped_degrees(p.facing) + limited(side, -most, most));
    }
  }
  const auto leaves = s.animation.info.cancels.of(p.clip);
  if (now < (leaves.empty() ? blend_out(p.clip) - 1 : anim::match_frames(leaves.back().frame, 1.0f, rate()))) return;
  const int32_t foot = last_foot();
  m.limit = m.fade = 0.0f;
  m.run_set = RunSet::normal;
  start_run(foot, false);
  m.pace = 0.3f;
  m.now.speed_class = 1, m.now.speed = 11.0f;
}

}  // namespace pes::match
