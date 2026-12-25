// Starting, running, stopping, and the changes between running and stepping.
#include <algorithm>
#include <cmath>

#include "match/player_move_rules.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
// The side a run begins with after a start in this direction, and the same for the quick starts (0x1425DD930, 0x1425DD940).
constexpr uint8_t kFootAfterStart[] = {0, 0, 0, 0, 0, 1, 1, 1, 1, 1}, kFootAfterQuickStart[] = {0, 1, 1, 1, 1, 1, 0, 0, 0, 0};
// How near the target must be for a sharp turn, by speed class: of about 45 and about 90 degrees, and right after a loose touch.
constexpr float kNear45[] = {0.3f, 0.5f, 1.25f, 1.5f}, kNear90[] = {0.7f, 1.25f, 2.0f, 3.0f}, kNear45Loose[] = {0.5f, 1.0f, 1.5f, 2.25f}, kNear90Loose[] = {1.25f, 2.0f, 3.5f, 4.5f};
constexpr float kStopAngle[] = {0, 45, 90, 135, 135, 0, -45, -90, -135, -135};
}  // namespace

// A half turn can go either way. He turns past the end of his route or the ball, whichever counts.
void MoveRules::turn_the_other_way_round() {
  if (turn_index != 4 && turn_index != 9) return;
  const auto swap = [&] {
    turn_index = turn_index == 4 ? 9 : 4;
    turn = turn_index == 4 ? -180.0f : 180.0f;
  };
  const float body = math::turn(p.facing, p.body_facing);
  if (std::fabs(body) > 39.375f && !same_side(body, turn)) return swap();
  const float to_end = order.route_points != 0 ? direction(p.position, order.route_end) : to_target;
  const float bend = math::turn(math::wrapped_degrees(to_target), math::wrapped_degrees(to_end)), size = std::fabs(bend), look = std::fabs(look_side);
  const auto fits = [&](float side) { return same_side(bend, side) || size > 135.0f || size < 45.0f; };
  if (look > 28.125f && look < 151.875f && fits(look_side)) {
    if (!same_side(turn, look_side)) swap();
    return;
  }
  const float side = math::turn(p.facing, attention(false));
  if (std::fabs(side) > 16.875f && std::fabs(side) < 163.125f) {
    if ((!same_side(bend, side) || size > 135.0f || size < 45.0f) && !same_side(turn, side)) swap();
  }
}

// Which way round a start to the back goes. True when that differs from the shorter way.
bool MoveRules::choose_start_side() {
  if (target_index != 4 && target_index != 9) return false;
  const auto swap = [&] {
    target_side = target_index == 4 ? -180.0f : 180.0f;
    target_index = target_index == 4 ? 9 : 4;
    return true;
  };
  const float to_end = order.route_points > 1 ? direction(p.position, order.route_end) : to_target;
  const float bend = math::turn(math::wrapped_degrees(to_target), math::wrapped_degrees(to_end)), size = std::fabs(bend), look = std::fabs(look_side);
  const auto fits = [&](float side) { return same_side(bend, side) || size > 135.0f || size < 45.0f; };
  if (look > 11.25f && look < 157.5f && fits(look_side) && size > 11.25f) return !same_side(target_side, look_side) && swap();
  const float side = math::turn(p.facing, attention(true));
  if (!(std::fabs(side) > 16.875f && std::fabs(side) < 163.125f) || !fits(side)) return false;
  return !same_side(target_side, side) && swap();
}

// On a start: he slips more easily when he has just been wrong-footed.
bool MoveRules::slips_at_start(bool reacts) {
  bool sure = false;
  if (ball_is_held()) {
    const MoveNeighbour& owner = s.players[static_cast<size_t>(s.match.ball_owner)];
    if (level(p.position, owner.position) < 5.0f && own_ball_opponent() && std::fabs(turn_between(running, to_target)) > 135.0f && last_kmh() > 2.5f) {
      const bool feint = owner.action == 18;
      sure = random.chance(s.match.wet ? (feint ? 95 : 70) : (feint ? 50 : 10));
    }
  }
  if (!reacts && !sure && !(m.now.speed_class > 0 && std::fabs(turn) > 135.0f)) return false;
  const bool sprint = want == 3;
  return reacts || sure || random.chance(s.match.wet ? (sprint ? 30 : 20) : (sprint ? 1 : 0));
}

// Starting right behind an opponent in his way he takes a longer or a side step first.
anim::Choice MoveRules::around_a_neighbour(int32_t row, int32_t column, anim::Choice clip) const {
  if (s.player > 21 || !one_of(column, {0, 2, 4, 13, 15, 17}) || !(one_of(row, {1389, 1390, 1393}) || (row >= 1375 && row <= 1380)) || s.opponents[0].player > 21) return clip;
  const MoveNeighbour& other = s.players[static_cast<size_t>(s.opponents[0].player)];
  if (other.action == 17 || other.action_value <= 0.7f || !other.action_counts) return clip;
  const float away = level(p.position, other.position);
  const Vec3 from = from_body(other.position);
  if (!(from.z > 0.0f) || std::fabs(turn_between(to_target, other.action_way)) >= 67.5f || other.kmh >= 16.0f) return clip;
  const float side = std::fabs(from.x);
  if (away < 0.7f && side < 0.5f && (column == 2 || column == 15 || side < (column == 4 || column == 13 ? 0.3f : 0.8f))) clip = choice(1395, column);
  if (away < 1.1f && side < 0.8f && ((one_of(column, {13, 15}) && from.x < -0.1f) || (one_of(column, {2, 4}) && from.x > 0.1f))) clip = choice(1397, column);
  return clip;
}

// The first step from standing. `turned`: he has just turned on the spot.
void MoveRules::start_moving(bool turned) {
  const bool reacts = reacting();
  if (want == -1) want = 1;
  if (look_elsewhere) return start_walking();
  const float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers));
  bool swapped = choose_start_side(), low = false;
  const bool quick = order.quick_start != 0, quick_2 = order.quick_start_2 != 0;
  if (!quick && !quick_2 && std::fabs(target_side) > 135.0f && want > 1 && (target_index == 3 || target_index == 8)) {
    const float side = math::turn(p.facing, attention(true));
    if (std::fabs(side) > 45.0f && !same_side(target_side, side)) {
      const float goal = turn_between(facing, s.other_goal);
      if (!same_side(goal, side) || s.match.area_line > std::fabs(p.position.x)) swapped = low = true;
    }
  }
  int32_t row = kWalkStartRows[static_cast<size_t>(want)][static_cast<size_t>(style)], column = kDirectionColumn[static_cast<size_t>(target_index)];
  if (low) {
    row = 1394;
  } else {
    if (order.quick_start_3) {
      row = 1382;
      if (straight(column)) column = look_side < 0.0f ? 9 : 8;
    }
    if (s.player <= 21 && one_of(row, {1377, 1380, 1382}) && straight(column) && s.runner.energy < 20 && s.frames_left > rate() * 3.0f) row = 1381;
  }
  anim::Choice clip = choice(row, column);
  if ((quick || quick_2) && want > 1) {
    row = 1391;
    if (!quick || low) {
      row = 1392;
      if (!swapped && (target_index == 4 || target_index == 9)) {
        float side = look_side;
        bool counts = true;
        if (std::fabs(side) <= 11.25f || std::fabs(side) >= 157.5f) {
          side = math::turn(p.facing, attention(false));
          counts = std::fabs(side) > 22.5f && std::fabs(side) < 157.5f;
        }
        if (counts && !same_side(target_side, side)) {
          target_index = target_index == 4 ? 9 : 4;
          target_side = target_index == 4 ? -180.0f : 180.0f;
        }
      }
    }
    column = kDirectionColumn[static_cast<size_t>(target_index)];
    clip = choice(row, column);
    m.foot = kFootAfterQuickStart[target_index];
  } else {
    if (in_play() && want > 0 && s.player <= 21 && !low && slips_at_start(reacts)) {
      row = 1393;
      column = kDirectionColumn[static_cast<size_t>(target_index)];
      clip = choice(row, column);
    }
    m.foot = kFootAfterStart[target_index];
  }
  clip = around_a_neighbour(row, column, clip);

  float fade = 0.16666667f, from = 0.0f;
  if (s.action == 74 ? (p.state == MoveState::stopping_run || p.state == MoveState::stopping_walk) && want < 1 && style == 3
                     : p.state == MoveState::entering && (s.last_action == 80 || s.last_action == 82)) fade = 0.4f;
  if (p.state == MoveState::along_the_line && clip.mirrored == p.mirrored && one_of(column, {4, 6, 8, 9, 11, 13}) && one_of(row, {1378, 1379, 1380, 1390})) from = 0.15f;
  start(clip, turned ? 1 : 0, fade, play, from);
  m.start_seconds = clip.clip < anim::kNoClip ? seconds_to_leave(clip.clip, play) : m.start_seconds;
  m.start_way = way_to_leave(clip.clip);
  const float rest = turn_between(math::wrapped_degrees(math::wrapped_degrees(facing) + kDirectionAngle[static_cast<size_t>(target_index)]), to_target);
  m.turn_rest = m.limit == 0.0f ? 0.0f : rest / m.limit;
  m.before.speed_class = limited(want, 0, 3), m.before.speed = limited(want_kmh, 5.0f, 28.0f);
  m.now.speed_class = limited(want - 1, 0, 2), m.now.speed = limited(want_kmh, 5.0f, 16.0f);
  m.now.direction = target_index, m.now.style = style;
  m.goal = to_target;
  enter(MoveState::starting);
  end_spin();
}

// The first step in any direction while looking elsewhere.
void MoveRules::start_walking() {
  int32_t speed = limited(want, 0, 2);
  float kmh = limited(want_kmh, 5.0f, 16.0f);
  if (m.now.speed_class >= 1) {
    m.now.speed = kmh, m.now.speed_class = speed;
  } else {
    speed = 0, kmh = 5.0f;
    m.now.speed_class = 0, m.now.speed = 5.0f;
  }
  const int32_t index = direction_index(turn_between(turned_towards(facing, to_look, 22.5f), to_target)), column = kDirectionColumn[static_cast<size_t>(index)];
  int32_t row = kWalkRows[static_cast<size_t>(speed)][static_cast<size_t>(style)];
  const bool back = straight_back(column);
  if (back && row == 1338) row = random.chance(50) ? 1339 : 1338;
  else if (back && row == 1346) row = random.chance(20) ? 1347 : 1346;
  if (row == 1326 || (order.kind == 5 && speed == 0 && (style == 2 || style == 3))) row = 1328;
  const anim::Choice clip = choice(row, column);
  m.foot = kWalkFoot[static_cast<size_t>(index)];
  m.before.direction = m.now.direction, m.now.direction = index;
  m.before.speed = kmh, m.before.speed_class = speed;
  float seconds = 0.15f, fade = 0.2f;
  if (!(speed < 1 || (speed < 2 && keeper_style()))) {
    const float share = acceleration_share(s.runner, s.covers);
    fade = seconds = limited(0.15f - share * share * 0.049999997f, 0.10000001f, 0.15f);
  }
  float play = start_playback_speed(s.runner.body);
  if (style == 4) play = target_distance < 1.5f ? limited(math::ramp_up(target_distance, 0.2f, 1.5f) * play, 0.8f, 1.5f) : limited(1.0f * play, 0.8f, 1.5f);
  start(clip, 0, fade, play, entry_seconds(clip.clip));
  m.limit = seconds;
  m.time = 0.0f;
  m.now.style = style;
  m.goal = to_target;
  enter(MoveState::walking);
  end_spin();
}

bool MoveRules::turns_sharply() const {
  if (want == -1) return true;
  const int32_t speed = m.now.speed_class;
  if ((sharp & 0xFD) != 0 && (!look_elsewhere || speed >= 3) && speed >= 2) {
    if (turn_index == 0 || turn_index == 5) return false;
    if (turn_index != 1 && turn_index != 6) return true;
    return sharp != 3 && target_distance > 2.5f && std::fabs(turn) > 56.25f && speed < 3;
  }
  bool early = order.early_turn, loose = false;
  if (s.player <= 21 && one_of(s.match.touch_kind, {1, 2, 10, 13}) && order.kind == 5 && s.match.frame - s.match.touch_frame < frames(12.0f) && !look_elsewhere) {
    loose = early = true;
  }
  const float size = std::fabs(turn);
  if (ball_is_held()) {
    const MoveNeighbour& owner = s.players[static_cast<size_t>(s.match.ball_owner)];
    const float away = level(p.position, owner.position);
    if (away < 2.0f && target_distance > away && route_distance > away && size > 67.5f && std::fabs(turn_between(running, owner.way)) > 67.5f && own_ball_opponent() && speed > 1) {
      return true;
    }
  }
  const size_t c = static_cast<size_t>(std::max(0, speed));  // a run always has a class; the original does not check it
  switch (turn_index) {
    case 0: case 5: return false;
    case 1: case 6: {
      const float near = (loose ? kNear45Loose : kNear45)[c] + math::ramp_up(size, 33.75f, 67.5f);
      return near > target_distance && near > route_distance && early;
    }
    case 2: case 7: {
      const float from = (loose ? kNear90Loose : kNear90)[c], near = from + (from - kNear45Loose[c]) * math::ramp_up(size, 67.5f, 112.5f);
      if (near > target_distance && near > route_distance) return true;
      return (want > 2 && speed < 2 && m.pace < 0.4f && size > 90.0f) || want < 1 || size > 101.25f;
    }
    default: return true;
  }
}

// Straight on, a clip begins with the foot that is in front.
bool MoveRules::mirrored_by_foot() const {
  const int32_t foot = last_foot();
  if (foot == 1 || foot == 3) return foot == 1;
  const Vec3 left = from_body(s.left_foot), right = from_body(s.right_foot);
  if (foot == 2) return left.y < 0.25f && left.z < -0.27f && right.z > -0.1f;
  return !(right.y < 0.25f && right.z < -0.27f && left.z > -0.1f);
}

// For a turn of 90 to 180 degrees: whether to turn the long way round, past the ball or what he looks at.
bool MoveRules::goes_the_long_way(int32_t column, float way, float least_turn, float most) const {
  if (!in_play() || !one_of(column, {2, 4, 13, 15})) return false;
  const bool wide = column == 2 || column == 15;
  const float ball = direction(p.position, ball_in(frames(4.0f))), looks = std::fabs(turn_between(facing, to_look));
  const bool at_ball = ball_is_held() || looks <= 11.25f || looks >= 168.75f || s.match.frame - s.match.touch_frame <= frames(10.0f);
  const float look = at_ball ? ball : math::wrapped_degrees(to_look);
  const float side = turn_between(to_target, look), size = std::fabs(side);
  if (!same_side(side, turn_between(to_target, facing)) && size > (wide ? 84.375f : 112.5f) && size < most) return true;
  if (!wide || !(std::fabs(way) > least_turn)) return false;
  const float from_facing = turn_between(facing, look), away = std::fabs(from_facing);
  const float least = s.player > 21 || std::fabs(turn_between(facing, s.own_goal)) <= 67.5f ? 67.5f : 39.375f;
  return !same_side(way, from_facing) && away > least && away < 163.125f;
}

bool MoveRules::speed_up() {
  const bool reacts = reacting();
  const float drifts = std::fabs(turn_between(facing, running));
  if (s.player <= 21) {
    int32_t other = s.match.ball_owner;
    if (other > 21) {
      const int32_t near = nearest_opponent(1.5f, 0.0f, 90.0f);
      if (near <= 21 && s.players[static_cast<size_t>(near)].work == 5) other = near;
    }
    if (drifts < 45.0f && other <= 21) {
      const MoveNeighbour& o = s.players[static_cast<size_t>(other)];
      const bool away = s.player >= 11, other_away = other >= 11;
      if (level(p.position, o.position) < 1.5f && away != other_away && std::fabs(from_body(o.position).x) < 1.1f) {
        const Vec3& push = s.contact.push;
        if (s.contact.pushes && push.x * push.x + push.y * push.y + push.z * push.z > 0.0f && s.contact.player == other) return false;
      }
    }
  }
  const float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers)), kmh = last_kmh();
  float way = turn;
  if (drifts > 5.625f) way = turn_between(turned_towards(running, facing, drifts * 0.8f), to_target);
  int32_t index = direction_index(way);
  const float size = std::fabs(way);
  const bool bends = !(size < 67.5f);
  const int32_t speed = m.now.speed_class;
  if (!(speed >= (bends ? 1 : 0) && speed != 3 && want == 3 && !look_elsewhere && m.pace < 0.65f && kmh > (bends ? 11.0f : 0.5f) && route_distance > 2.0f)) return false;
  if (size < 45.0f) index = index == 1 ? 0 : index == 6 ? 5 : index;
  turn_the_other_way_round();
  const int32_t column = kDirectionColumn[static_cast<size_t>(index)];
  int32_t row = reacts ? 1468 : 1475;
  if (straight(column) && s.player <= 21 && s.runner.energy < 20 && s.frames_left > rate() * 3.0f) row = 1469;
  if (goes_the_long_way(column, way, 123.5f)) row = 1467;
  const anim::Choice found = choice(row, column);
  if (found.clip < 0) return false;
  bool mirrored = found.mirrored;
  if (straight(column)) mirrored = mirrored_by_foot();
  float from = 0.0f;
  if (!straight(column) || row == 1468) {
    if (found.clip == 3042 && kmh < 11.0f) {
      Vec3 back = from_body(s.left_foot), front = from_body(s.right_foot);
      if (!mirrored) std::swap(back, front);
      if (back.z < -0.4f && back.x < 0.25f && back.y < 0.2f && front.z > 0.1f && front.x < 0.25f && front.y < 0.2f) from = 0.15f;
    }
  } else {
    float least = m.pace > 0.55f ? 8.0f : 13.5f;
    if (one_of(p.clip, {2235, 2238, 2240})) least = 11.0f;
    if (row == 1469) from = kmh <= 17.2f ? 0.0f : 0.5f;
    else if (kmh > 22.0f) from = 0.75f, mirrored = !mirrored;
    else if (!(kmh <= 17.2f)) from = 0.5f;
    else if (kmh > least) from = 0.25f, mirrored = !mirrored;
  }
  start({found.clip, mirrored}, 0, 0.16666667f, play, from);
  m.before.speed_class = m.now.speed_class, m.before.speed = m.now.speed;
  m.now.speed = 28.0f, m.now.speed_class = 3, m.now.style = style, m.now.direction = index;
  m.goal = to_target;
  enter(MoveState::speeding_up);
  end_spin();
  return true;
}

bool MoveRules::slow_down() {
  const float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers)), kmh = last_kmh();
  if (static_cast<uint32_t>(want) > 1) return false;
  if (look_elsewhere && (std::fabs(turn) >= 33.75f || std::fabs(look_side) >= 67.5f)) return false;
  const bool to_ball = order.kind == 5;
  if (m.pace <= (to_ball ? 0.7f : 0.5f) || kmh <= (to_ball ? 22.0f : 19.0f) || route_distance <= 1.0f) return false;
  if (std::fabs(turn) < 33.75f) turn_index = turn_index == 1 ? 0 : turn_index == 6 ? 5 : turn_index;
  turn_the_other_way_round();
  const int32_t column = kDirectionColumn[static_cast<size_t>(turn_index)];
  int32_t row = 1481;
  if (s.action != 74 && !one_of(order.kind, {1, 33, 114}) && !s.match.ball_dead && (in_play() || to_ball)) {
    if (s.attack_side * p.position.x <= s.last_line * s.attack_side + 0.3f || std::fabs(turn_between(to_target, s.to_line)) >= 90.0f || to_ball) row = 1482;
  }
  if (straight(column) && s.player <= 21 && s.runner.energy < 20 && !to_ball) {
    if (!in_play() || s.match.ball_dead || level(p.position, s.match.play_place) > 20.0f) row = random.chance(40) ? 1633 : 1634;
  }
  if (goes_the_long_way(column, turn, 0.0f)) row = 1484;
  const anim::Choice found = choice(row, column);
  if (found.clip < 0) return false;
  const bool mirrored = straight(column) ? mirrored_by_foot() : found.mirrored;
  start({found.clip, mirrored}, 0, 0.16666667f, play, straight(column) && found.clip == 2899 ? 0.2f : 0.0f);
  m.before.speed_class = m.now.speed_class, m.before.speed = m.now.speed;
  m.now.speed = 11.0f, m.now.speed_class = 1, m.now.style = style, m.now.direction = turn_index;
  m.goal = to_target;
  enter(MoveState::slowing_down);
  end_spin();
  return true;
}

// From a run into side or back steps, when he shall look where he does not run. True also when it is due but he is still too fast.
bool MoveRules::run_to_side(float most_pace) {
  if (style == 7 || !look_elsewhere || want == -1) return false;
  const float size = std::fabs(turn), look = turn_between(to_look, to_target), wide = std::fabs(look);
  if (!(m.pace > 0.15f) || !(route_distance > 1.0f || size > 90.0f) || wide <= 50.625f) return false;
  const int32_t index = direction_index(turn_between(facing, to_target)), column = kDirectionColumn[static_cast<size_t>(index)];
  const auto ball_side = [&](float of_60) { return turn_between(facing, direction(p.position, ball_in(frames(of_60)))); };
  const bool easy = want < 2 && m.pace <= 0.6f;
  bool mirrored;
  int32_t row, after;
  float rest;
  if (wide >= 123.75f && (wide >= 135.0f || size >= 33.75f)) {
    row = m.pace < 0.6f || easy ? 1503 : 1506;
    if ((m.pace < 0.22500001f && one_of(column, {0, 2, 15, 17})) || column == 6 || column == 11) {
      if (same_side(turn, ball_side(4.0f))) return false;
    }
    if (choice(row, column).clip < 0) return false;
    if (!(m.pace <= most_pace + 0.6f)) return true;
    mirrored = choice(row, column).mirrored;
    if (index == 0 || index == 5) {
      const float ball = direction(p.position, ball_in(frames(20.0f))), to_run = turn_between(ball, to_target), to_front = turn_between(ball, facing);
      const float body = math::turn(p.facing, p.body_facing);
      mirrored = runs_sideways() && std::fabs(body) > 22.5f ? body > 0.0f : (std::fabs(to_front) <= 175.0f ? to_front : to_run) < 0.0f;
    }
    rest = to_target + 180.0f;
    after = mirrored ? 4 : 9;
  } else {
    const bool right = look < 0.0f;
    bool behind = right ? column == 11 || column == 13 : column == 4 || column == 6;
    if (m.pace < 0.3f && !behind && one_of(column, {4, 6, 11, 13})) return false;
    row = m.pace < 0.3f || easy ? (keeper_style() ? 1494 : 1496) : 1498;
    if (behind) {
      const float ball = ball_side(4.0f), away = std::fabs(ball);
      if (!same_side(turn, ball) && away > 90.0f && away < 157.5f) behind = false;
    }
    if ((style == 0 || style == 1 || style == 4) && one_of(column, {6, 8, 9, 11})) row = row == 1494 ? 1496 : 1500;
    if ((want > 1 && style == 4 && straight(column)) || behind) return false;
    row += right;
    if (choice(row, column).clip < 0) return false;
    if (!(m.pace <= most_pace + 0.6f)) return true;
    mirrored = choice(row, column).mirrored;
    rest = to_target - (right ? -90.0f : 90.0f);
    after = right ? 7 : 2;
  }
  m.goal = to_target;
  m.turn_rest = rest;
  start({choice(row, column).clip, mirrored}, 0, 0.16666667f, step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers)), 0.0f);
  m.before = {m.before.exact, m.now.speed, m.before.style, m.now.speed_class, 5};
  m.now = {m.now.exact, limited(want_kmh, 5.0f, 28.0f), style, limited(want, 0, 3), after};
  enter(MoveState::run_to_side_steps);
  end_spin();
  return true;
}

// What a sharp turn depends on besides the order: whether he loses his footing, and how much the change of direction surprises him.
MoveRules::Footing MoveRules::footing() {
  Footing f;
  const MoveMatch& match = s.match;
  const int32_t since = match.frame - match.touch_frame;
  const float ball = direction(p.position, ball_in(frames(20.0f))), ball_way = math::direction_degrees(match.ball_velocity);
  if (ball_is_held()) {
    const MoveNeighbour& owner = s.players[static_cast<size_t>(match.ball_owner)];
    if (!(level(p.position, owner.position) < 5.0f) || !own_ball_opponent() || !(std::fabs(turn_between(to_target, ball)) < 67.5f)) return f;
    const float before = math::direction_degrees(match.touch_velocity);
    const bool new_way = std::fabs(turn_between(ball_way, before)) > 45.0f || std::fabs(length(match.ball_velocity) * 3.6f - length(match.touch_velocity) * 3.6f) > 20.0f;
    if (!new_way || since >= frames(20.0f)) return f;
    // Percent, by wet pitch, a turn above 78.75 degrees, the opponent's skill move (18), and running at full speed.
    constexpr int32_t kSlips[2][2][2][2] = {{{{0, 2}, {2, 7}}, {{0, 4}, {5, 15}}}, {{{5, 25}, {15, 45}}, {{15, 45}, {30, 60}}}};
    f.slips = random.chance(kSlips[match.wet][!(std::fabs(turn) <= 78.75f)][owner.action == 18][m.now.speed_class >= 3]);
    if (!f.slips) f.surprise = 1.0f;
    return f;
  }
  if (s.player > 21) return f;
  const bool others = match.touch_player != s.player, touched = match.touch_kind >= 9 && match.touch_kind <= 14;
  if (others || touched) {
    const float most = others && touched ? 0.7f : 0.2f;
    if (std::fabs(turn_between(to_target, direction(p.position, s.heads_for))) > 45.0f && std::fabs(turn_between(to_target, direction(p.position, match.play_place))) < 45.0f) {
      const float now = static_cast<float>(since), from = static_cast<float>(frames(20.0f));
      f.surprise = most * (from < now ? (now < 60.0f ? (now - 60.0f) / (from - 60.0f) : 0.0f) : 1.0f);
    }
  }
  const int32_t near = nearest_opponent(4.0f, 0.0f, 90.0f);
  if (near > 21 || !one_of(s.players[static_cast<size_t>(near)].clip, {930, 931, 1217, 1218, 1219})) return f;
  if (std::fabs(turn_between(to_target, ball)) >= 90.0f || std::fabs(turn_between(to_target, ball_way)) >= 90.0f) return f;
  const int32_t percent = match.wet ? 95 : 25;
  f.slips = random.chance(m.now.speed_class == 2 ? 80 * percent / 100 : percent);
  f.surprise = 1.0f;
  return f;
}

// A sharp turn in the run: one clip that brakes, turns and runs on. Where there is none he stops.
void MoveRules::turn_run() {
  constexpr int32_t kNone = 3045;
  const int32_t speed = m.now.speed_class;
  if ((speed < 1 && (speed < 0 || keeper_style())) || want <= -1 || turn_index == 0 || turn_index == 5) return stop_run();
  const bool reacts = reacting(), wet = s.match.wet;
  const Footing f = footing();
  turn_the_other_way_round();
  int32_t column = kDirectionColumn[static_cast<size_t>(turn_index)], row = kNone;
  const float size = std::fabs(turn);
  const bool back = straight_back(column), tired = s.player <= 21 && back && !s.runs_on && s.runner.energy < 20 && s.frames_left > rate() * 3.0f;
  bool sprint = false, falls = false;
  const auto long_way = [&] { return goes_the_long_way(column, turn, -1.0f, 360.0f); };
  // With the target near, a clip that turns by 45 degrees more.
  const auto turn_more = [&] {
    if (target_distance <= 3.0f && one_of(column, {2, 4, 6, 11, 13, 15})) column += column <= 6 ? -2 : 2;
  };
  const auto steady = [&](int32_t less) { return random.chance(std::clamp((s.player <= 21 ? s.balance - less : 70) - (wet ? 20 : 0), 0, 99)); };
  const auto has = [&](int32_t r) { return choice(r, column).clip >= 0; };

  if (speed < 2) {
    row = want == 3 ? (reacts ? 1468 : 1465) : 1459;
    sprint = want == 3 && !reacts;
    if ((order.kind != 30 || std::fabs(turn_between(facing, s.to_line)) > 135.0f) && long_way()) {
      row = want == 3 ? 1467 : 1461;
      sprint = sprint || want == 3;
    }
    if (tired && (row == 1459 || row == 1465)) row = 1462;
    else if (row == 1465) turn_more();
  } else if (speed == 2) {
    if (sharp == 0) return stop_run();
    if (want == 3) {
      row = reacts ? 1468 : 1475;
      sprint = !reacts;
    } else if (want >= 1 || keeper_style()) {
      row = want < 1 ? 1493 : reacts ? 1487 : keeper_style() ? 1473 : 1470;
      if (long_way()) row = 1472;
    }
    if (tired && one_of(row, {1471, 1473, 1475, 1477})) row = 1474;
    falls = f.slips;
    if (s.player <= 21 && size > 67.5f && one_of(row, {1468, 1475}) && want == 3) {
      const int32_t other = steady(0) ? 1487 : 1488;
      const int32_t percent = static_cast<int32_t>(wet ? f.surprise * 15.0f + (size > 90.0f ? 5.0f : 2.0f) : f.surprise * 3.0f + 0.0f);
      if (random.chance(has(other) ? percent : 0)) row = other;
      else if (falls || random.chance(wet ? 1 : 0)) row = 1489, falls = true;
    }
    if (one_of(row, {1471, 1473, 1475, 1477})) turn_more();
  } else if (speed == 3) {
    if (sharp != 0) {
      sprint = want >= 3;
      if (want >= 3) row = 1478;
      else if (want < 1) row = style <= 2 ? 1481 : 1493;
      else if (long_way()) row = want >= 2 ? 1472 : 1484;
      else row = keeper_style() ? 1473 : 1470;
    }
    const int32_t other = steady(10) ? 1490 : 1491;
    falls = f.slips;
    if (s.player <= 21 && size > 67.5f) {
      const float percent = wet ? f.surprise * 30.0f + (size > 90.0f ? 10.0f : 5.0f) : f.surprise * 20.0f + (size > 90.0f ? 5.0f : 2.0f);
      if (random.chance(has(other) ? static_cast<int32_t>(percent) : 0)) row = other, sprint = false;
      else if (falls || random.chance(wet ? 2 : 0)) row = 1492, falls = true, sprint = false;
    }
  } else {
    return stop_run();
  }
  if (row == kNone || !has(row)) return stop_run();
  start(choice(row, column), 0, 0.16666667f, step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers)), 0.0f);
  m.before.speed_class = speed, m.before.speed = m.now.speed;
  if (row == 1493) m.now.speed_class = 0, m.now.speed = 5.0f;
  else if (sprint) m.now.speed_class = 3, m.now.speed = 28.0f;
  else if (speed >= 2 || want > 1) m.now.speed_class = 2, m.now.speed = 16.0f;
  else m.now.speed_class = 1, m.now.speed = 11.0f;
  m.now.style = style;
  m.now.direction = turn_index;
  m.goal = to_target;
  enter(falls ? MoveState::falling : MoveState::sharp_turn);
  end_spin();
}

// Out of a run: a clip that ends standing, turned to where he shall look or go next.
void MoveRules::stop_run() {
  const float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers));
  const bool turns = want > -1 && !look_elsewhere;
  int32_t index = turns ? target_index : look_index;
  float side = turns ? target_side : look_side;
  const int32_t speed = limited(m.now.speed_class, 0, 3);
  const float body = math::turn(p.facing, p.body_facing), bent = std::fabs(body);
  if (in_play() && one_of(index, {3, 4, 8, 9}) && std::fabs(side) > 146.25f) {
    const float ball = math::turn(p.facing, attention(false)), least = bent > 22.5f && same_side(body, ball) ? 11.25f : 22.5f;
    if (std::fabs(ball) > least && 180.0f - least > std::fabs(ball) && !same_side(side, ball)) {
      const bool right = index == 3 || index == 4;
      side = right ? -180.0f : 180.0f;
      index = right ? 9 : 4;
    }
  }
  // From a run with the hips turned he goes on turning the way they point.
  const auto to = [&](float angle) { side = angle, index = direction_index(angle); };
  if (one_of(p.clip, {37, 72, 75, 78, 2229, 2230, 2231, 2232, 2233, 2250, 2888, 2895, 2898, 2906, 3011, 3077, 3133})) {
    const float sign = body <= 0.0f ? -1.0f : 1.0f;
    if (bent > 22.5f && !same_side(side, sign)) {
      if (bent <= 33.75f) to(sign * -90.0f);
      else if (std::fabs(side) >= 146.25f) to(sign * 180.0f);
      else to(sign * -45.0f);
    }
  } else if (p.clip == 2247 && std::fabs(side) > 45.0f) {
    to(side <= 0.0f ? -45.0f : 45.0f);
  }
  index = index == 4 ? 3 : index == 9 ? 8 : index;
  int32_t as = style;
  if (s.player <= 21 && one_of(order.kind, {51, 52, 77}) && (style == 2 || style == 3)) as = 1;
  anim::Choice clip = stop_clip(speed, as, index);
  float fade = 0.16666667f;
  if (one_of(clip.clip, {3054, 3058, 3106, 3107, 3010, 2885, 2886})) {
    fade = bent > 22.5f && (body > 0.0f ? clip.mirrored : body < 0.0f && !clip.mirrored) ? 0.25f : 0.2f;
  } else if (clip.clip == 3629) {
    const float left = from_body(s.left_foot).z, right = from_body(s.right_foot).z;
    if (left > 0.0f && right < 0.0f) clip.mirrored = false;
    else if (left < 0.0f && right > 0.0f) clip.mirrored = true;
  }
  start(clip, 0, fade, play, 0.0f);
  const float middle = kStopAngle[index], width = one_of(index, {3, 4, 8, 9}) ? 11.25f : 22.5f;
  m.goal = limited(side, middle - width, middle + width) + facing;
  m.before = {m.before.exact, m.now.speed, m.before.style, m.now.speed_class, m.now.direction};
  m.now.direction = index, m.now.style = style;
  enter(MoveState::stopping_run);
  end_spin();
}

anim::Choice MoveRules::stop_clip(int32_t speed, int32_t as, int32_t index) const {
  int32_t row = kStopRows[static_cast<size_t>(speed)][static_cast<size_t>(as)];
  if (!one_of(order.kind, {1, 17, 112}) && speed == 2) row = 1410;
  return choice(row, kDirectionColumn[static_cast<size_t>(index)]);
}

// Out of side or back steps, or a slow run.
void MoveRules::stop_steps() {
  m.drift = 0.0f;
  if (m.now.speed_class < 1) {
    start_standing(style < 8 ? standing_row() : 1441, 0.2f);
    m.limit = (m.now.speed_class == -1 || m.time < 0.2f) && last_kmh() < 5.0f ? 0.03f : 0.1f;
    m.time = m.clip_time = 0.0f;
    m.now.style = style <= 1 ? 2 : style == 4 ? 5 : style;
    m.fade = 0.35f;
    enter(MoveState::standing);
  } else {
    const float way = math::direction_degrees(last_step());
    float to = math::wrapped_degrees(p.facing + limited(look_side, -67.5f, 67.5f));
    if (std::fabs(math::turn(p.body_facing, to)) > 90.0f) to = math::wrapped_degrees(p.facing + limited(look_side, -45.0f, 45.0f));
    const int32_t index = direction_index(turn_between(to, way));
    m.now.direction = index;
    m.drift = turn_between(math::wrapped_degrees(kDirectionAngle[static_cast<size_t>(index)] + p.facing), way) / (rate() * 0.16666667f);
    float play = step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers));
    if (play > 1.5f || play < 0.9f) play = 1.0f;
    const int32_t row = kWalkStopRows[static_cast<size_t>(limited(m.now.speed_class, 0, 2))][static_cast<size_t>(style == 8 ? 2 : style)];
    start(choice(row, kDirectionColumn[static_cast<size_t>(index)]), 0, 0.2f, play, 0.0f);
    m.now.style = style;
    enter(MoveState::stopping_walk);
  }
  m.turn_rest = m.goal = 0.0f;
  end_spin();
}

void MoveRules::running_on() {
  const bool slow_keeper = m.now.speed_class < 1 && keeper_style();
  if (want == -1 && (look_elsewhere || !in_play())) return stop_run();
  const bool quick = order.quick_start || order.quick_start_2 || order.quick_start_3;
  if (quick && (want > 1 || order.quick_start_3) && m.pace <= 0.6f && !look_elsewhere) return start_moving(false);
  if (speed_up() || slow_down()) return;
  const float size = std::fabs(turn), top = highest_pace(s.runner);
  if (!look_elsewhere && want > 2 && (m.pace < 0.22500001f || (last_kmh() < 11.0f && size > 78.75f)) && route_distance > 3.0f && size > 56.25f) return start_moving(false);
  if (run_to_side((top - 0.6f) * 0.5f)) return;

  if (((turn_index != 0 && turn_index != 5) || m.pace <= 0.15f) && turns_sharply()) {
    const int32_t speed = m.now.speed_class;
    const float slow = limited(0.6f - (math::ramp_up(size, 67.5f, 135.0f) * 0.7f + 0.2f) * 0.3f, 0.3f, 0.6f);
    if (look_elsewhere && speed < 3 && slow >= m.pace) {
      const float ahead = std::fabs(math::turn(p.facing, math::direction_degrees(last_step()))), kmh = s.kmh * math::table_sine(ahead + 90.0f, 1.0f);
      const bool stopped = p.state_before == MoveState::stopping_run || p.state_before == MoveState::stopping_walk;
      if (!(kmh > 5.0f && (kmh > 13.5f || !stopped))) m.now.speed_class = 0, m.now.speed = kmh;
      else if (kmh < 11.0f) m.now.speed_class = 1, m.now.speed = kmh;
      return stop_steps();
    }
    const float brake = speed == 3 ? 4.0f : speed == 2 ? (want >= 2 ? 2.5f : 1.0f) : 0.5f;
    if (look_elsewhere && speed < 3 && std::fabs(turn_between(to_target, to_look)) > 56.25f) return stop_run();
    if (brake * (1.0f - math::ramp_up(size, 90.0f, 157.5f) * 0.5f) > route_distance) return stop_run();
    return turn_run();
  }
  if (look_elsewhere && want != -1 && m.clip_time >= m.fade && (top - 0.6f) * 0.5f + 0.6f >= m.pace) {
    const bool on = turn_index == 0 || turn_index == 5 || ((turn_index == 1 || turn_index == 6) && !slow_keeper);
    if (!on) return m.pace < 0.3f ? stop_steps() : route_distance < 2.0f ? stop_run() : turn_run();
    return run_to_steps(slow_keeper);
  }
  if (m.time >= m.limit) change_run();
}

// From a slow run into steps in any direction, still looking elsewhere.
void MoveRules::run_to_steps(bool slow_keeper) {
  const float look = turn_between(to_target, to_look);
  float wide = last_kmh() > 19.0f ? 22.5f : slow_keeper ? 45.0f : 56.25f;
  const float body = math::turn(p.facing, p.body_facing);
  if (runs_sideways() && std::fabs(body) > 22.5f) {
    const bool agrees = body <= 0.0f ? look <= 0.0f : look >= 0.0f;
    wide = limited(wide, 0.0f, agrees ? 90.0f : 45.0f);
  }
  float to = to_look;
  const float size = std::fabs(look + turn);
  if (size > wide) to = to_look - (look >= 0.0f ? 1.0f : -1.0f) * (size - wide);
  m.before.direction = m.now.direction;
  const int32_t index = direction_index(turn_between(to, to_target));
  m.now.direction = index;
  m.turn_rest = turn_between(p.facing, to_target - kDirectionAngle[static_cast<size_t>(index)]);
  m.goal = to_target;
  int32_t speed = limited(want, 0, 2);
  float kmh = limited(want_kmh, 5.0f, 16.0f);
  if (m.pace > 0.6f) speed = 2, kmh = 16.0f;
  if (m.now.speed_class != speed) speed = speed <= m.now.speed_class ? m.now.speed_class - 1 : m.now.speed_class + 1;
  m.before.speed_class = m.now.speed_class, m.before.speed = m.now.speed;
  m.now.speed = kmh, m.now.speed_class = speed;
  const int32_t as = style <= 1 ? 2 : style;
  int32_t row = kWalkRows[static_cast<size_t>(speed)][static_cast<size_t>(as)];
  if (row == 1326 || (order.kind == 5 && speed == 0 && (as == 2 || as == 3))) row = 1328;
  const anim::Choice clip = choice(row, kDirectionColumn[static_cast<size_t>(index)]);
  const float play = start_playback_speed(s.runner.body), from = entry_seconds(clip.clip);
  if (one_of(clip.clip, {2838, 2844, 2845})) start(clip, 0, 0.2f, play, from);
  else if (p.mirrored == clip.mirrored) start(clip, 2, 0.2f, play, 0.0f);
  else start(clip, 3, 0.2f, play, from);
  m.time = m.clip_time = 0.0f;
  m.limit = m.fade = 0.2f;
  m.now.style = as;
  enter(MoveState::run_to_walk);
}

// Another kind of run: tired, at the ball, or shoulder to shoulder with an opponent.
void MoveRules::change_run() {
  RunSet set = run_set(false);
  float side = 0.0f;
  if (s.player <= 21 && s.opponents[0].player <= 21) {
    const MoveNeighbour& me = s.players[static_cast<size_t>(s.player)];
    const MoveNeighbour& other = s.players[static_cast<size_t>(s.opponents[0].player)];
    const float ahead = static_cast<float>(frames(4.0f));
    const Vec3 mine = plus(me.position, ahead, me.step), his = plus(other.position, ahead, other.step);
    side = turn_between(facing, direction(mine, his));
    const float size = std::fabs(side), reach = s.action == 74 ? 0.45f : math::ramp_up(static_cast<float>(s.physical), 50.0f, 95.0f) * 0.3f + 0.7f;
    if (reach > level(mine, his) && size > 11.25f && std::fabs(turn_between(p.facing, other.facing)) < 67.5f) {
      const RunSet close = size < 112.5f ? RunSet::guard_side : size >= 157.5f || (size > 112.5f && want < 2) ? RunSet::guard_back : RunSet::guard_side_far;
      if (m.run_set != close || p.mirrored == (side < 0.0f)) set = close;
    }
  }
  if (set == m.run_set) return;
  const float fade = set == RunSet::normal && m.run_set != RunSet::normal ? 0.2f : 0.13333334f;
  m.run_set = set;
  want = limited(want, 0, 3);
  bool mirrored = p.mirrored;
  if (set == RunSet::sideways_mirrored || set == RunSet::sideways_low_mirrored || set == RunSet::sideways_sprint_mirrored) mirrored = true;
  else if (set == RunSet::sideways || set == RunSet::sideways_low || set == RunSet::sideways_sprint) mirrored = false;
  else if (set == RunSet::guard_side || set == RunSet::guard_side_far || set == RunSet::guard_back) mirrored = side < 0.0f;
  result.clip = ClipStart{kRunClips[static_cast<size_t>(set)][static_cast<size_t>(want)], mirrored, fade, 1.0f, 0.0f, mirrored == p.mirrored ? 2 : 3, set, 0.0f};
  m.time = m.clip_time = m.fade = 0.0f;
  m.limit = 0.2f;
  m.now.direction = 0, m.now.style = style;
}

// Out of steps to the side or back: into a run, or into steps to another side. False when he goes on as he is.
bool MoveRules::side_to_run() {
  const bool reacts = reacting(), keeper = keeper_style();
  if (style == 7) return false;
  const float kmh = last_kmh(), size = std::fabs(turn), looks_at = std::fabs(look_side);
  if ((size < 45.0f && looks_at < 45.0f && look_elsewhere ? 4.0f : 1.5f) > kmh) return false;
  float way = turn_between(facing, running);  // the side he moves to
  const auto between_two = [](float v) { return (v > 33.75f && v < 56.25f) || (v > 123.75f && v < 146.25f); };
  if (between_two(std::fabs(way))) {
    const float moves = math::direction_degrees(last_step());
    if (running != moves && std::fabs(running - moves) < 45.0f) way = turn_between(facing, moves);
  }
  const float away = std::fabs(way), look = turn_between(to_look, to_target), looks = std::fabs(look), ahead = std::fabs(target_side);
  const float wide = math::ramp_up(route_distance, 0.5f, 2.0f) * 45.0f + 112.5f;
  const int32_t speed = m.now.speed_class;
  const bool far = route_distance > 1.5f || size > wide;
  const bool at_look = s.runner.work == 47 || (s.runner.work >= 29 && s.runner.work <= 31);  // his decision wants the look point watched
  const auto watched = [&](float of_60) { return at_look ? math::wrapped_degrees(to_look) : direction(p.position, ball_in(frames(of_60))); };

  // Both ends of the rule: begin the clip, and what he does after it.
  const auto begin = [&](anim::Choice clip, float fade) {
    m.foot = clip.mirrored;
    m.goal = to_target;
    start(clip, 0, fade, step_playback_speed(s.runner.body, acceleration_share(s.runner, s.covers)), 0.0f);
    m.before.speed_class = speed, m.before.speed = m.now.speed;
    m.now.style = style;
    end_spin();
  };
  const auto run = [&](int32_t most_class, float most_kmh, int32_t from) {
    const int32_t c = limited(want, 0, most_class);
    const float v = limited(want_kmh, 5.0f, most_kmh);
    m.pace = limited(pace_for(order.exact, c, v), 0.0f, highest_pace(s.runner));
    m.now.speed = v, m.now.speed_class = c;
    m.before.direction = from, m.now.direction = 5;
    enter(MoveState::walk_to_run);
    return true;
  };
  const auto step = [&](float rest, int32_t from, int32_t to) {
    m.turn_rest = to_target - rest;
    m.now.speed_class = limited(want, 0, 2), m.now.speed = limited(want_kmh, 5.0f, 16.0f);
    m.before.direction = from, m.now.direction = to;
    enter(MoveState::other_side_steps);
    return true;
  };

  if (speed > -1 && away > 135.0f && far) {  // he moves backwards
    const bool as_he_goes = same_side(target_side, turn) && size < 45.0f;
    const int32_t index = direction_index(as_he_goes ? 0.0f : turn_between(facing + 180.0f, to_target));
    int32_t column = kDirectionColumn[static_cast<size_t>(index)];
    if (want > -1 && (!look_elsewhere || looks <= 67.5f)) {
      int32_t row = 1583;
      if (speed == 0 || !(kmh >= 5.0f)) row = want <= 2 ? (want > 1 ? 1575 : 1574) : reacts ? 1581 : 1576;
      else if (speed == 1) row = want <= 0 && keeper ? 1577 : want <= 1 ? 1578 : reacts ? 1581 : want == 2 ? 1579 : 1580;
      else if (want < 2) row = 1582;
      else if (reacts) row = 1581;
      else if (want > 2) row = 1585;
      if (straight(column)) {
        const float ball = turn_between(p.facing, watched(20.0f));
        const bool pressed = ball_is_held() && own_ball_opponent();
        const float least = pressed ? 11.25f : 33.75f, back = pressed ? 140.625f : 146.25f;
        const bool by_ball = ahead > back && (std::fabs(ball) > least || std::fabs(ball) > 22.5f);
        column = (by_ball || !(ahead <= 168.75f) ? ball : target_side) < 0.0f ? 9 : 8;
      }
      bool past = false;
      if (want > 0 && (column == 11 || column == 6) && size < 56.25f && ahead > 135.0f) {
        const float ball = turn_between(facing, watched(10.0f));
        past = (!same_side(target_side, turn) || ahead > 174.375f) && std::fabs(ball) > 22.5f && (!same_side(target_side, ball) || same_side(turn, ball));
      }
      if (past) row = 1586, column = column == 11 ? 9 : 8;
      else if (row == 1583 && one_of(style, {2, 3, 5, 6}) && (column == 11 || column == 6)) row = 1584;
      if (choice(row, column).clip >= 0) {
        begin(choice(row, column), 0.16666667f);
        return run(3, 28.0f, way > 0.0f ? 4 : 9);
      }
    } else if (speed > 0 && want > 0 && look_elsewhere && looks > 67.5f && looks < 112.5f) {
      const bool other = look < 0.0f;
      const int32_t row = (want < 2 && speed < 2 ? 1587 : 1591) + other;
      const anim::Choice clip = choice(row, column);
      if ((!straight(column) || looks_at >= 67.5f) && clip.clip >= 0) {
        if ((clip.clip == 77 && size < 67.5f) || (clip.clip == 76 && away < 168.75f)) return false;
        begin(clip, 0.16666667f);
        return step(other ? -90.0f : 90.0f, way > 0.0f ? 4 : 9, other ? 7 : 2);
      }
    }
  }

  // He moves sideways.
  if (std::fabs(look_elsewhere ? look_side : target_side) < 67.5f && size < 11.25f && (away < 67.5f || away > 112.5f)) return false;
  if (speed <= -1 && (looks_at <= 67.5f || size <= 67.5f)) return false;
  if (away < 45.0f || away > 135.0f || !far || (looks_at < 22.5f && size < 22.5f && look_elsewhere)) return false;
  const bool right = way >= 0.0f;
  float bend = turn_between((right ? 1.0f : -1.0f) * 90.0f + facing, to_target);
  int32_t index = direction_index(bend);
  if (want > -1 && !(look_elsewhere && looks >= 45.0f) && !(away < 61.875f && size <= 45.0f)) {
    bool sprint = want > 2 && !reacts, none = false;
    int32_t row;
    if (speed >= 2) {
      row = want < 2 ? 1541 : want == 2 || index == 0 || index == 5 ? 1543 : 1547;
      if (want >= 2 && reacts) row = 1537;
      sprint = sprint && row == 1547;
    } else {
      const bool walks = speed < 1;
      if (want > 2) {
        row = reacts ? 1537 : walks ? 1519 : 1533;
        if (!reacts && std::fabs(bend) > 56.25f && std::fabs(bend) <= 67.5f && (right ? bend > 0.0f : bend < 0.0f)) {
          bend = right ? 70.0f : -70.0f;
          index = direction_index(bend);
        }
      } else if (want == 2) {
        row = walks ? 1515 : 1529;
      } else {
        row = want <= 0 && keeper ? (walks ? 1509 : 1523) : (walks ? 1511 : 1525);
      }
    }
    int32_t column = kDirectionColumn[static_cast<size_t>(index)];
    if (right ? one_of(column, {11, 13, 15}) : one_of(column, {2, 4, 6})) {
      const bool at_ball = ball_is_held() || looks_at <= 11.25f || looks_at >= 168.75f || s.match.frame - s.match.touch_frame <= frames(10.0f);
      const float ball = turn_between(facing, at_ball && !at_look ? direction(p.position, ball_in(frames(16.0f))) : math::wrapped_degrees(to_look)), balls = std::fabs(ball);
      const float least = column == 11 || column == 6 ? (std::fabs(bend) <= 45.0f ? 56.25f : 50.625f) : 11.25f;
      if (!same_side(way, ball) && balls > least && balls < 157.5f && ahead > 90.0f && !same_side(bend, ball)) {
        // the row stays
      } else if (size < 33.75f && ahead < 135.0f && want > 1) {
        column = column == 6 ? 8 : 9;
      } else if ((right ? column == 15 : column == 2) || (speed >= 2 && want <= 0)) {
        none = true;
      } else if (speed >= 2) {
        row = want >= 3 ? 1549 : 1545;
        sprint = sprint && want >= 3;
      } else if (want > 2) {
        row = reacts ? 1539 : speed < 1 ? 1521 : 1535;
      } else {
        row = speed < 1 ? (want <= 1 ? 1513 : 1517) : (want <= 1 ? 1527 : 1531);
      }
    }
    const anim::Choice clip = choice(row - right, column);
    if (!(straight(column) && (ahead < 67.5f || ahead > 146.25f)) && !none && clip.clip >= 0) {
      const float left_foot = from_body(s.left_foot).z, right_foot = from_body(s.right_foot).z;
      begin(clip, left_foot > 0.4f && right_foot > 0.4f ? 0.4f : left_foot > 0.2f && right_foot > 0.2f ? 0.3f : 0.16666667f);
      const bool fast = sprint && clip.clip != 3176 && clip.clip != 2866;
      return run(fast ? 3 : 2, fast ? 28.0f : 16.0f, way > 0.0f ? 2 : 7);
    }
  }
  const int32_t column = kDirectionColumn[static_cast<size_t>(index)], from = way > 0.0f ? 2 : 7;
  float to = look;
  if (want != -1 && speed > 0 && kmh > 5.0f && (look_elsewhere ? looks > 67.5f && looks < 135.0f : ahead > 90.0f && size > 78.75f)) {
    if (!look_elsewhere && !(looks >= 11.25f && looks <= 157.5f)) to = turn_between(watched(20.0f), to_target);
    const anim::Choice clip = choice((want >= 2 ? 1556 : 1552) + (way < 0.0f ? 2 : 0) + (to < 0.0f), column);
    if (clip.clip >= 0) {
      begin(clip, 0.16666667f);
      return step(to < 0.0f ? -90.0f : 90.0f, from, to > 0.0f ? 2 : 7);
    }
  }
  if (want > 0 && (look_elsewhere ? looks >= 135.0f : ahead > 157.5f && size > 78.75f && size < 101.25f)) {
    const int32_t row = want >= 2 ? (speed < 2 ? 1564 : 1572) : (speed >= 1 ? 1566 : 1562);
    const anim::Choice clip = choice(row + (way < 0.0f), column);
    if ((!straight(column) || looks_at >= 67.5f) && clip.clip >= 0) {
      if ((clip.clip == 3154 && size < 67.5f) || (clip.clip == 3172 && size < 22.5f)) return false;
      begin(clip, 0.16666667f);
      return step(180.0f, from, to > 0.0f ? 4 : 9);
    }
  }
  if (want > -1 && speed > 0 && kmh > 8.0f && (index == 4 || index == 9)) {
    const anim::Choice clip = choice(1556 + (way < 0.0f ? 2 : 0) + (to < 0.0f), column);
    if (clip.clip >= 0) {
      begin(clip, 0.16666667f);
      step(to < 0.0f ? -90.0f : 90.0f, from, to > 0.0f ? 2 : 7);
      m.now.speed = 11.0f, m.now.speed_class = 1;
      return true;
    }
  }
  return false;
}

MoveResult move_player(const MoveOrder& order, const PlayerMotion& before, const MoveSituation& situation, MatchRandom& random) {
  MoveRules rules(order, before, situation, random);
  rules.step();
  rules.result.memory = rules.m;
  return rules.result;
}

}  // namespace pes::match
