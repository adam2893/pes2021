#include "match/kick_speed.h"

#include <algorithm>
#include <cmath>

#include "math/angle.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;

// By speed class; a short swing, then a full one. The last row belongs to type 150, the end mark of the types: the original has no row for it
// and reads what follows its table.
constexpr SpeedLimits kLimits[][2] = {
    {{10.0f, 35.0f}, {30.0f, 37.5f}},   {{10.0f, 40.0f}, {30.0f, 42.5f}},   {{10.0f, 45.0f}, {30.0f, 47.5f}},  {{0.0f, 30.0f}, {0.0f, 30.0f}},
    {{30.0f, 97.5f}, {30.0f, 118.0f}},  {{30.0f, 97.5f}, {30.0f, 105.0f}},  {{30.0f, 105.0f}, {30.0f, 105.0f}}, {{30.0f, 90.0f}, {30.0f, 95.0f}},
    {{30.0f, 83.0f}, {30.0f, 87.0f}},   {{10.0f, 80.0f}, {20.0f, 80.0f}},   {{10.0f, 70.0f}, {20.0f, 75.0f}},  {{10.0f, 70.0f}, {20.0f, 70.0f}},
    {{10.0f, 50.0f}, {15.0f, 60.0f}},   {{10.0f, 45.0f}, {15.0f, 55.0f}},   {{10.0f, 45.0f}, {15.0f, 45.0f}},   {{-60.0f, 60.0f}, {10.0f, 60.0f}}};

float square(float v) { return v * v; }
float between(float at_0, float at_1, float percent) { return ((at_1 - at_0) * percent) / 100.0f + at_0; }
bool in(int v, int first, int last) { return v >= first && v <= last; }
// Headers under pressure or in the run: a group of its own in several rules.
bool special_header(int type) { return in(type, 10, 13) || in(type, 121, 134); }

// Which row of the limits: the type's own, but some types change with the height of the ball, the direction or the ball's speed past the player.
int speed_class(const Kicker& k, const KickMotion& m, const KickSpeedSetting& s, int& own) {
  own = k.clip == 2197 ? 1 : kick_type(m.type).speed_class;
  const auto fast_ball = [&] {
    const Vec3 ball = s.path.step(0, s.world.steps_per_second), player = k.position - k.last_position;
    const float limit = 25.0f * 1000.0f / (s.world.steps_per_second * 3600.0f);
    return square(ball.z - player.z) + square(ball.x - player.x) >= limit * limit;
  };
  switch (m.type) {
    case 42: case 46:
      if (m.height_step >= 2) own = m.zone == 15 || m.zone == 17 ? 12 : 11;
      break;
    case 60: case 61:
      if ((m.zone == 2 || m.zone == 4) && fast_ball()) own = 13;
      break;
    case 73: own = m.height_step >= 4 ? 12 : m.height_step >= 2 ? 9 : own; break;
    case 84: case 85: case 87: case 88: case 90:
      if (fast_ball()) own = 12;
      break;
    case 103:
      if (in(k.clip_request, 4, 6)) own = 7;
      break;
    default: break;
  }
  if (kick_type(m.type).technique <= 1 && special_header(m.type) && m.zone != 9) own = 0;
  return in(m.type, 119, 120) ? 12 : own;
}

// 0 to 1: 40 to 99 of kicking power, with the last points worth less.
float power_share(float kicking_power) {
  const float share = kicking_power > 95.5f ? ramp_up(kicking_power, 95.0f, 99.0f) * 0.017857134f + 0.98214287f : ramp_up(kicking_power, 40.0f, 96.0f);
  return share * share;
}

struct Swing {
  bool full = false, across = false;  // across: over the body, more than 15 degrees
  float aside = 0;                    // degrees between the run and the kick
};

// The zone counted again when the player still turns while kicking.
int8_t zone_while_turning(const Kicker& k, const KickMotion& m, float aim, const KickSpeedSetting& s) {
  if (!is_open_play_kick(k.action) || k.turned_share <= 0.01f) return m.zone;
  const float from_run = math::turn(math::wrapped_degrees(k.run_direction), aim);
  float from_before = math::turn(math::wrapped_degrees(k.turned_from), aim);
  if (std::fabs(from_before) <= std::fabs(from_run)) return m.zone;
  if ((from_run < 0.0f) != (from_before < 0.0f)) from_before = from_before * -1.0f;
  float angle = math::turn(math::wrapped_degrees(from_run), math::wrapped_degrees(from_before)) * k.turned_share + from_run;
  if (k.with_left) angle = angle * -1.0f;
  return kick_zone(angle, m.type, math::turn(k.facing, math::direction_degrees(s.path.step(1, s.world.steps_per_second))));
}

struct Loss {
  float poor = 0, good = 0;  // share of the speed lost by a player without and with skill
  bool ahead = true;         // the kick does not go far aside
};
Loss loss_by_zone(int8_t zone, const Swing& w, int technique) {
  switch (zone) {
    case 2: case 15: return w.full ? Loss{1.0f, 0.95f, false} : Loss{0.95f, 0.9f, false};
    case 4: case 13: {
      const float far = (technique == 4 ? ramp_up(w.aside, 75.0f, 105.0f) : ramp_up(w.aside, 90.0f, 120.0f)) * 0.2f;
      return w.full ? Loss{far + 0.43f, far + 0.22f, false} : Loss{far + 0.49f, far + 0.33f, false};
    }
    case 17: return {1.0f, 1.0f, false};
    case 7: case 9: case 11:
      if (!w.across) return {0.1f, 0.0f, true};
      [[fallthrough]];
    case 6: return w.full ? Loss{0.31f, 0.12f, true} : Loss{0.35f, 0.1f, true};
    default: return {0.0f, 0.0f, true};
  }
}

// A kick to the side or across the body is slower. Returns whether it goes ahead.
bool lose_by_direction(float& most, const Kicker& k, const KickMotion& m, const Swing& w, float aim, float power, const KickSpeedSetting& s,
                       MatchRandom& random) {
  const Loss loss = loss_by_zone(zone_while_turning(k, m, aim, s), w, kick_type(m.type).technique);
  float skill = static_cast<float>(random.below(1501)) / 10000.0f + power * 0.85f;
  if (k.action != kShot) {
    skill = static_cast<float>(random.below(1001)) / 10000.0f + (power * 0.1f + 0.8f);
  } else if (m.zone == 9 || m.zone == 11 || (m.zone == 7 && !w.across)) {
    skill = static_cast<float>(random.below(10001)) / 10000.0f;
  } else if (m.type == 73) {
    skill = skill * 0.9f + 0.1f;
  }
  const float percent = skill * 100.0f;
  const float lost = between(loss.poor, loss.good, percent);
  float share = w.full ? between(0.4f, 0.32f, percent) : between(0.35f, 0.2f, percent);
  float from = w.full ? between(63.36f, 65.2f, percent) : between(55.0f, 78.91f, percent), to = w.full ? 105.0f : 97.5f;
  if (special_header(m.type) || k.clip == 2428) share = share + 0.1f, from = from + -10.0f, to = to + -10.0f;
  most = (1.0f - (ramp_up(most, from, to) * share) * lost) * most;
  return loss.ahead;
}

// The ball's own speed and the run add to the kick, most of all when the ball comes towards the player.
void add_ball_speed(float& most, const Kicker& k, const KickMotion& m, int own_class, const KickSpeedSetting& s, MatchRandom& random) {
  const Vec3 way = s.path.step(0, s.world.steps_per_second), past = way - k.run;
  const float to_kmh = ((s.world.steps_per_second * 60.0f) * 60.0f) / 1000.0f;
  const float relative = to_kmh * std::sqrt((past.y * past.y + past.x * past.x) + past.z * past.z);
  const float ball = to_kmh * std::sqrt((way.y * way.y + way.x * way.x) + way.z * way.z) * 0.97f;
  const float speed = std::fmin(std::fmax(relative, ball), 70.0f);
  const float against = ramp_up(std::fabs(math::turn(math::direction_degrees(way), k.facing_at_kick)), 100.0f, 160.0f);
  const float straight = ramp_down(std::fabs(math::turn(math::wrapped_degrees(k.run_direction), k.facing_at_kick)), 100.0f, 150.0f);
  const float less = std::fmin(against, straight), more = std::fmax(against, straight);
  const float weight = own_class == 1 ? 0.55f : own_class == 2 ? 0.6f : 0.5f;
  const float share = ((more - less) * (weight * 100.0f)) / 100.0f + less;
  if (!is_header(k)) {
    const float part = speed * 0.85f;
    most = std::fmax((part / 5.0f) * share + most, (share * 0.5f + 0.5f) * (most / 10.0f) + part);
    return;
  }
  const float unskilled = ramp_down(static_cast<float>(k.abilities.heading), 40.0f, 99.0f);
  float kept = 0.9f - static_cast<float>(random.either_way(1001)) / 1000.0f * (unskilled * 0.05f);
  if (own_class == 0) kept = kept + -0.1f;
  else if (in(m.type, 23, 24)) kept = kept + -0.4f;
  const float part = kept * speed;
  most = std::fmax((part / 5.0f) * share + most, (most / 10.0f + part) * (math::table_sine(share * 90.0f, 1.0f) * 0.3f + 0.7f));
}

// A shot straight ahead from standing, or while running away from the kick's direction, is a little slower.
void lose_by_run(float& most, const Kicker& k, bool full, bool with_the_ball, float power, const KickSpeedSetting& s, MatchRandom& random) {
  const float way = full ? k.facing_at_kick : math::wrapped_degrees(k.run_direction);
  const float cos = math::table_sine(way + 90.0f, 1.0f), sin = math::table_sine(way, 1.0f);
  const Vec3 ahead{sin * 1.0f + cos * 0.0f, 0.0f, cos * 1.0f - sin * 0.0f};
  const float to_kmh = ((s.world.steps_per_second * 60.0f) * 60.0f) / 1000.0f;
  const float run = to_kmh * ((ahead.y * k.run.y + ahead.x * k.run.x) + ahead.z * k.run.z);
  const float running = full ? ramp_up(run, 5.0f, 25.0f) : ramp_up(run, -7.0f, 10.0f);
  const float fast = full ? ramp_up(most, 82.8f, 118.0f) : ramp_up(most, 81.0f, 97.5f);
  const float poor = full ? 0.22f : 0.15f;
  float loss = full ? 0.09f : 0.1f;
  if (k.action == kShot) loss = (((static_cast<float>(random.below(1000) - 500) / 5000.0f + (power * 0.8f + 0.1f)) * 100.0f) * (loss - poor)) / 100.0f + poor;
  loss = loss * fast;
  if (with_the_ball) loss = loss * 0.3f;
  most = (loss * running + (1.0f - loss)) * most;
}
}  // namespace

KickSpeed kick_speed(const Kicker& k, const SpeedLimits& limits, const KickSpeedSetting& s, MatchRandom& random) {
  KickSpeed r{limits, false};
  if (k.motion.type < -1 || k.motion.type > kKickTypes) return r;
  if (k.action == 65) return {{30.0f, 120.0f}, false};
  const KickMotion m = or_default(k.motion, k.action);
  const int technique = kick_type(m.type).technique;
  Swing swing{.full = k.approach >= 0.2f || m.swing != 0};
  int own_class = 0;
  const int row = speed_class(k, m, s, own_class);
  r.limits = kLimits[row][swing.full && technique != 8 ? 1 : 0];
  float& most = r.limits.most;

  const Vec3 way = s.aim - k.position;
  const float aim = math::direction_degrees(way);
  swing.aside = std::fabs(math::turn(math::wrapped_degrees(k.run_direction), aim));
  swing.across = m.zone == 7 && swing.aside > 15.0f;

  const float ability = std::fmin(99.0f, std::fmax(40.0f, static_cast<float>(k.abilities.kicking_power) + ramp_up(k.approach, 0.15f, 0.3f) * 5.0f));
  const float power = power_share(ability);
  if (technique == 4) {
    float weak = swing.full ? 25.0f : 7.5f;
    if (k.action == kShot) weak = weak * (1.0f - ramp_up(s.power, 0.75f, 1.0f) * 0.7f);
    most = most - (weak * (swing.full ? ramp_up(most, 83.6f, 118.0f) : ramp_up(most, 80.5f, 97.5f))) * (1.0f - power);
  }
  const bool turns = technique == 2 || technique == 3 || technique == 4 || technique == 7 || technique == 12;
  const bool ahead = turns && lose_by_direction(most, k, m, swing, aim, power, s, random);
  if (!is_header(k) && k.abilities.left_footed != k.with_left)
    most = std::fmin(most, ramp_up(static_cast<float>(k.abilities.weak_foot), 0.0f, 3.0f) * 20.0f + 100.0f);

  const float before = most;
  add_ball_speed(most, k, m, own_class, s, random);
  const float gained = most - before;
  bool strong = false;
  if (s.special_action && ahead) {
    strong = true;
    most = ramp_down(most, 110.0f, 130.0f) * 10.0f + most;
  }
  if (gained > 3.5f && ahead && technique == 4 && !in(m.type, 121, 134)) {
    float wanted = swing.full ? 122.0f : 118.0f;
    wanted = wanted - (m.height_step >= 6 ? 6.0f : m.height_step >= 4 ? 4.0f : m.height_step >= 2 ? 2.0f : 0.0f);
    const float skilled = ramp_up(ability, 40.0f, 99.0f), spread = (1.0f - skilled * skilled) * 10.0f;
    most = (((static_cast<float>(random.below(1000)) * spread) / 1000.0f + (wanted - spread)) + most) * 0.5f;
    strong = r.with_the_ball = true;
  }
  if (is_open_play_kick(k.action)) {
    if (technique == 4 && ((m.zone == 7 && !swing.across) || m.zone == 9 || m.zone == 11)) lose_by_run(most, k, swing.full, strong, power, s, random);
    if (!is_header(k) && s.opponent_strength) {
      const float stronger = ramp_up(static_cast<float>(k.abilities.strength - *s.opponent_strength), -20.0f, 20.0f);
      const float loss = ramp_up(most, 74.8f, 120.0f) * 0.17f;
      most = (loss * stronger + (1.0f - loss)) * most;
    }
  }
  if (is_header(k)) most = std::fmin(most, in(m.type, 23, 24) ? 45.0f : 70.0f);
  if (m.type == 86) r.limits.least = 0.0f;
  return r;
}

}  // namespace pes::match
