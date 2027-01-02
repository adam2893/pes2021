// The way and the gait in which a goalkeeper is to go next, and the clip for them: what he would play if nothing had to join it to the present clip.
// 0x14070C6F0
#include "match/keeper_move_rules.h"

#include <cmath>

#pragma STDC FP_CONTRACT OFF

namespace pes::match {
namespace {
constexpr int32_t kToBall = 5;   // MoveOrder::kind: he goes to meet the ball
constexpr int32_t kStays = 17;   // name probable
bool is_side_run(int32_t clip) { return one_of(clip, {1845, 3719}); }
}  // namespace

// Without the rules that hold him back or let him sprint.
int32_t KeeperRules::gait_asked() const {
  int32_t g = gait >= 3 ? 2 : gait == 2 ? 1 : 0;
  if (was_called) g = kmh > 22.0f ? 3 : kmh > 13.5f ? 2 : kmh > 8.0f ? 1 : g;
  if (stands || slow_steps) {
    if (keeper_style() && g >= 1 && faces_off < 45.0f) g = stands ? 0 : 1;
    return stands && order.kind == kStays ? 0 : g;
  }
  const bool just_began = kmh < 8.0f && g >= 1 && !one_of(s.last_action, {3, 5, 6}) && s.action_frames < second() && k.clip == kNone;
  if (just_began || (way_off > 45.0f && distance < 1.0f && gait <= 2)) return 0;
  if (g < 2) return g;
  if (kmh < 8.0f) return 1;
  return distance < 1.8f && s.match.touch_kind != 6 && v.ball_distance < 15.0f && opponent < 15.0f ? 0 : g;
}

// Sets `used`; whether there is no room to change it for a wide run.
bool KeeperRules::limits_gait() {
  const Vec3 step = last_step();
  bool held = false;
  if (to_back(direction)) {
    const Vec3 way = scaled(math::unit(heading(static_cast<float>(direction) * 45.0f + p.facing, std::sqrt(step.z * step.z + step.x * step.x))), 6.0f);
    held = beyond_line(way.x + p.position.x);
  }
  if (!k.ahead_only && order.kind == kToBall) held = true;
  const float top = (p.clip >= 1973 && p.clip <= 1975) || (p.clip >= 1985 && p.clip <= 1987) || (p.clip >= 2008 && p.clip <= 2010) ? 11.0f : 13.5f;
  if (!sprints && to_back(direction) && (distance < 2.0f || angle(p.facing, p.body_facing) > 30.0f)) held = true;
  if (stands) held = true;
  if (!may_sprint || held || (k.direction < 0 && kmh <= top)) {
    if (distance < 0.6f) used = 0;
    else if (distance < 1.0f && used > 1) used = 1;
  } else {
    const bool goes_far = plan_distance > 3.0f && distance > 1.0f;
    if (sprints && (distance > 2.0f || goes_far)) used = 3;
    if (kmh > 8.0f && faces_off < 60.0f && (distance > 2.2f || goes_far)) used = 3;
  }

  const bool out = beyond_line(rate() * step.x + p.position.x);
  bool tight = sprints ? !may_sprint || out || opponent <= 15.0f : out || opponent <= 10.0f;
  if (s.match.touch_kind == 5) tight = true;
  used_first = used;
  if (kmh < 11.0f) tight = true;
  if (sprints && used <= 1) used = 2;
  return tight;
}

void KeeperRules::next_step() {
  next = stepping = linked = kNone;
  faces_own = own(faces), faces_side = math::turn(0.0f, faces_own), faces_off = std::fabs(faces_side);
  way_off = std::fabs(turn_between(way_now, goes));
  turns_first = turns_here = reverses = stops_first = false;
  opponent = s.player <= 21 && s.opponents[0].player <= 21 ? std::sqrt(s.opponents[0].distance_squared) : 100.0f;
  slow_steps = steps_slowly(p.clip), stands = stops(p.clip), sprints = keeper_sprints(p.clip);
  if (just_fell() && kmh < 5.0f) stands = true;
  brakes = slows(p.clip), turning_back = turns_back(p.clip);

  used = gait_asked();
  direction = octant(own(goes));
  const float most = order.kind != kToBall ? 100.0f : rate() * 2.0f > s.frames_left ? 180.0f : 135.0f;
  if (faces_off > most && (stands || (k.gait == 1 && k.direction == 0) || (distance < 1.0f && k.direction == 0))) turns_here = true;
  const bool tight = limits_gait();
  if (!(used == 0 && (style == 4 ? 0.2f : 0.4f) > distance && idles(p.clip))) clip_of_gait(tight);
  between = false;
  if (used >= 1 || k.gait >= 1) go_between();
  judge_turn(tight);
}

void KeeperRules::clip_of_gait(bool tight) {
  const int32_t was = k.direction >= 0 ? k.direction : octant(way_own), off = std::abs(was - direction);   // not round the circle, as in the original
  if (k.gait == 0 || stands) {
    if (off >= 2 && !may_sprint) used = 0;
    if (!stands) used = std::min(used, 1);
    else if (kmh < 5.0f && !may_sprint) used = 0;
  }
  if (brakes) used = off < 3 || may_sprint ? std::min(used, 1) : 0;

  // The original compares a direction on the pitch with one seen from his front.
  const Vec3 to_target = own(heading(target_way, 1.0f));
  const bool aside = direction == 4 && std::fabs(turn_between(p.facing, math::direction_degrees(to_target))) < 170.0f;
  if (aside && used == 3 && (to_target.x >= 0.0f) == p.mirrored) used = 2;
  if (used == 3) {
    if (order.kind == kStays && (to_back(direction) || !sprints)) used = 2;
    else if (direction == (turn_between(p.facing, target_way) >= 0.0f ? 5 : 3)) used = 2;
  }

  next = rows.going[static_cast<size_t>(used)][static_cast<size_t>(direction)];
  if (direction != 0 && direction != 4) mirrored = direction > 4;
  else if (is_side_run(next)) mirrored = one_of(k.clip, {1836, 3713}) ? p.mirrored : turn_between(faces, p.facing) < 0.0f;
  else mirrored = p.mirrored;
  if (aside && used == 2) mirrored = to_target.x < 0.0f;
  if (used < 2 || tight) return;
  reverses = k.gait >= 1 && k.direction == 0 && direction == 4;
  for (size_t g = 1; g < 4; ++g) {
    if ((p.clip == rows.going[g][0] && direction == 4) || (p.clip == rows.going[g][4] && direction == 0)) reverses = true;
  }
  if (reverses) mirrored = p.mirrored;
}

// Into another direction or gait he goes in steps of one gait and 45 degrees.
void KeeperRules::go_between() {
  const auto going = [&](int32_t g, int32_t d) -> int32_t { return rows.going[static_cast<size_t>(g)][static_cast<size_t>(d)]; };
  for (int32_t d = 1; d < 8 && p.mirrored != mirrored; ++d) {   // not the same clip for the other side
    if ((p.clip == going(used, d) && p.clip == next) || p.clip == going(3, d)) {
      mirrored = p.mirrored;
      next = to_back(k.direction) ? going(2, 4) : going(used < 3 ? 2 : 3, 0);
    }
  }
  if (stands || (brakes && kmh <= 11.0f) || (kmh <= 8.0f && (used < 2 || kmh <= 2.5f))) return;

  int32_t to_direction = direction, to_gait = used;
  const float way = static_cast<float>(direction) * 45.0f;
  const bool known = k.direction >= 0 && !(k.direction == 4 && one_of(k.clip, {1836, 3713, 1845, 3719}));
  const float old = known ? static_cast<float>(k.direction) * 45.0f : own(way_now), size = std::fabs(turn_between(old, way));
  if (size <= 67.5f) {
    if (k.direction == 4 && used > 2) to_gait = 2;
  } else {
    to_direction = octant(turned_towards(old, way, 45.0f));
    to_gait = used > 2 ? 2 : used == 2 ? 1 : used;
  }
  if (to_direction != direction) {
    if (k.gait < 2 && used > 2) to_gait = 2;
    if (k.gait == 0 || (kmh < 2.5f && !runs_off(p.clip) && !sprints_off(p.clip))) {
      to_direction = direction;
      if (used >= 2) to_gait = 1;
    }
    if (size >= 90.0f && used >= 2) {
      if (distance < 2.5f) to_gait = 2;
      if (distance < 2.0f && kmh < 22.0f) to_gait = 1;
    }
    if (size > 120.0f && used >= 2) to_gait = 2;
  }
  if (direction == to_direction && used == to_gait) return;

  between = true;
  if (to_direction == 0 || to_direction == 4) {
    mirrored = p.mirrored;
  } else {
    mirrored = to_direction > 4;
    if (p.mirrored != mirrored && to_gait >= 3) to_gait = 2;
  }
  next = going(to_gait, to_direction);
  if (beyond_line(heading(static_cast<float>(to_direction) * 45.0f + p.facing, 1.4f).x + p.position.x)) stops_first = true;
  if (size >= 90.0f && to_gait >= 2 && distance < 2.0f) stops_first = true;
}

// Whether he has to stop or to turn before he can go that way.
void KeeperRules::judge_turn(bool tight) {
  if (is_side_run(p.clip) && direction == 4) stops_first = true;
  if (distance < 1.0f && k.gait >= 3) stops_first = true;
  if (way_off > 60.0f && share > 0.0f) {
    if (k.direction == 0 && k.gait >= 3) stops_first = true;
    if (way_off > 135.0f) {
      turns_first = true;
      if (k.clip == kNone) stops_first = true;
    }
    if (way_off > 90.0f && faces_off > 60.0f && kmh < 8.0f) turns_first = true;
    if (brakes && kmh > 11.0f) stops_first = true;
    if (k.clip == kNone && faces_off > 60.0f) turns_first = true;
    if (way_off > 100.0f && !turning_back) judge_reverse(tight);
    if (order.kind == kToBall && faces_off > 90.0f) stops_first = true;
  } else if (faces_off > 60.0f) {
    turns_first = true;
  }

  if (turn_ends > 0 && turn_ends > played) turns_first = false;
  if (turns_first) {
    turns_here = true;
    if (distance < 1.0f) stops_first = true;
  } else if (used <= 1 && distance < 0.5f && plan_distance < 0.5f && kmh > 11.0f) {
    stops_first = true;
  }
  if (stands) {
    if (kmh < 5.0f) stops_first = false;
    reverses = false;
  }
  if (gait == 0) reverses = false, stops_first = true;
}

// He is to go back by more than 100 degrees.
void KeeperRules::judge_reverse(bool tight) {
  if (stands) {
    if (kmh > 11.0f) stops_first = true;
    return;
  }
  if (keeper_style()) return;
  if (k.gait >= 0) {
    if (brakes) {
      stops_first = true;
      return;
    }
    if (!between || distance <= 1.5f || kmh >= 11.0f) {
      if (faces_off < 45.0f || is_side_run(p.clip)) {
        const bool stops = order.kind == kToBall ? rate() * 2.0f >= s.frames_left || tight
                                                 : (distance < 1.0f || tight) && (kmh >= 11.0f || kmh <= 8.0f || distance <= 0.5f);
        (stops ? stops_first : reverses) = true;
        return;
      }
      if (gait >= 2 && way_off > 135.0f && !k.ahead_only && kmh > 8.0f) stops_first = true;
    }
  } else if (way_off > 135.0f && kmh > 8.0f) {
    stops_first = true;
  }
}

}  // namespace pes::match
