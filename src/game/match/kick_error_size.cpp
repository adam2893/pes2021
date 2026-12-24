#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

#include "match/kick_error.h"
#include "math/angle.h"
#include "math/crt_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;

constexpr float kBallRadius = 0.10868593f, kBallWidth = 0.21737187f, kDegrees = 57.295776f;

float clamped(float v) { return v <= 1.0f ? std::fmax(0.0f, v) : 1.0f; }
float flat_length(const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); }
float sign(float v) { return v >= 0.0f ? 1.0f : -1.0f; }
// a - (part * 100 * range) / 100, the way the game writes such steps.
float less(float a, float part, float range) { return a - ((part * 100.0f) * range) / 100.0f; }

// Groups of kick types; what the types of a group have in common is read off the rules only.
bool of_short_hop(int type) {
  constexpr int kTypes[] = {29, 30, 35, 37, 40, 41, 54, 62, 71, 138, 140, 143, 146};
  return std::find(std::begin(kTypes), std::end(kTypes), type) != std::end(kTypes);
}
bool of_early_touch(int type) { return in(type, 5, 6) || type == 9 || type == 72; }
bool of_stretch(int type) { return in(type, 14, 16) || in(type, 135, 142); }
bool of_reach(int type) { return type == 17 || type == 19 || type == 20 || type == 26 || in(type, 143, 147); }
bool of_diving_header(int type) { return in(type, 7, 9) || type == 12 || type == 13 || type == 24 || type == 27; }

// Four shares of quality, mixed so that the worst counts most.
float mixed(float a, float b, float c, float d) {
  std::array<float, 4> v{a, b, c, d};
  std::sort(v.begin(), v.end(), std::greater<>());
  float r = 1.0f;
  for (const float next : v) {
    const float least = std::fmin(r, next);
    r = (std::fmax(r, next) * least + least) * 0.5f;
  }
  return r;
}

// What the parts of the rule share.
struct Attempt {
  const Kicker& k;
  const KickErrorSetting& s;
  const Vec3& velocity;
  KickMotion m;
  int technique = 0, group = 0;
  bool header = false, special = false, short_hop = false;
  float rate = 0;       // steps per second
  Vec3 ball_step;       // the ball's next step, metres
  float ability = 0;
  float ball_kmh = 0, kick_kmh = 0;
  float heading = 0;    // of the kick, degrees
  float aside = 0;      // degrees between run and kick
  float cramped = 0;    // 0 to 0.9: a hard kick with contact group 1

  float kmh(float metres_per_frame) const { return ((rate * 60.0f) * 60.0f) / 1000.0f * metres_per_frame; }
  float rise() const { return flat_length(velocity); }
  bool first_time_skill() const { return !header && k.abilities.has(k.action == kShot ? Skill::FirstTimeShot : Skill::OneTouchPass); }
  // The mean of the ball's speed and its speed past the player.
  float meeting_speed() const {
    const float speed = (kmh(math::length(ball_step - k.run)) + ball_kmh) * 0.5f;
    return first_time_skill() ? speed * 0.8f : speed;
  }
};

// Some movements and kicks far round the body count as another zone.
int8_t zone_of_error(const Kicker& k, const KickMotion& m, int group, float heading) {
  int8_t zone = m.zone;
  switch (k.clip) {
    case 2480: case 2484: case 2625: case 2626: case 2629:
      if (m.type == 43 || m.type == 58) zone = 9;
      break;
    case 2494: zone = 15; break;
    case 2592: case 2685: zone = 13; break;
    default: break;
  }
  const bool full = m.swing != 0;
  if (!(k.stance < 360.0f) || !(m.swing == 1 || group == 2) || group > 2) return zone;
  const float turned = math::turn(math::wrapped_degrees(k.stance), heading), round = k.with_left ? turned * -1.0f : turned;
  if (round > 157.5f) return 17;
  const float limit = group == 0 ? (full ? 125.0f : 130.0f) : group == 1 ? (full ? 115.0f : 120.0f) : (full ? 110.0f : 115.0f);
  return round > limit ? 15 : zone;
}

float cramped_by_speed(const Attempt& c) {
  if (c.group != 1) return 0;
  const float kmh = c.kick_kmh;
  float part = 0;
  if (in(c.m.zone, 0, 2) || in(c.m.zone, 15, 17)) part = ramp_up(kmh, 50.0f, 60.0f) * 0.9f;
  else if (in(c.m.zone, 3, 4) || in(c.m.zone, 13, 14)) part = ramp_up(kmh, 60.0f, 75.0f) * 0.9f;
  else if (in(c.m.zone, 5, 12)) part = ramp_up(kmh, 65.0f, 85.0f) * 0.9f;
  return with_backspin(c.k.clip_request) ? part * 0.5f + 0.5f : part;
}

// --- The likely side of each error.

// A crossing ball pulls the kick along; the stick of a user does the rest.
float side_chance(const Attempt& c) {
  if (c.technique == 0 || c.technique == 1 || c.technique == 5 || c.technique == 8) return 0.5f;
  float pull = 0;
  if (c.k.action != kShot) {
    const float way = -sign(math::turn(math::direction_degrees(c.s.kick.speed.path.velocity), c.heading));
    const bool easy = c.technique == 7 || c.special;
    pull = way * ramp_up(c.kmh(flat_length(c.ball_step)), easy ? 9.0f : 30.0f, easy ? 15.000001f : 50.0f);
    if (c.technique != 7) {
      if (c.special) pull = c.group == 2 ? pull * 0.2f : pull;
      else if (c.group == 0 || c.group == 3) pull = pull * 0.3f;
      else if (c.group == 1) pull = pull * 0.15f;
      else if (c.group == 2) pull = pull * 0.1f;
    }
  }
  const float chance = clamped(pull + 0.5f);
  if (!(chance > 0.49f && chance < 0.51f) || !c.s.by_user || c.k.action == kShot || c.s.kick.cross) return chance;
  const float stick = math::turn(c.heading, math::wrapped_degrees(c.s.stick_direction));
  return chance + (ramp_up(stick, 5.0f, 25.0f) * 0.4f) * sign(stick);  // as in the original: a stick to the left has no effect
}

float height_chance(const Attempt& c) {
  const float height = c.s.kick.speed.path.point(0).position.y;
  if (height >= 0.3260578f) {
    const float effort = c.k.action == kShot && !c.header ? ramp_up(c.s.kick.speed.power, 0.5f, 0.9f) : 0.0f;
    const float climb = c.kmh(c.ball_step.y), rising = ramp_up(climb, -8.0f, 8.0f);
    const float free = c.group == 0 ? rising * 0.9f + 0.05f : c.group == 1 ? rising * 0.7f + 0.15f : c.group == 2 ? rising * 0.5f + 0.25f : 0.5f;
    const float base = 1.0f - ((1.0f - free) * ramp_up(height, kBallWidth, 0.43474373f)) * (1.0f - effort);
    float push = sign(c.ball_step.y) * ramp_up(climb, 10.0f, 20.0f);
    if (c.group == 0 || c.group == 3) push = push * 0.2f;
    else if (c.group == 1) push = push * 0.1f;
    else if (c.group == 2) push = push * 0.0f;
    return clamped(push + base);
  }
  switch (c.k.clip_request) {
    case 1: case 2: case 3: case 7: return 0.5f;
    case 9: case 10: case 12: case 13: case 14: return 0.75f;
    default: break;
  }
  const float running = ramp_up(c.k.run_kmh, 10.0f, 25.0f) * 20.0f;
  const float across = 0.5f - ramp_up(c.aside, 80.0f - running, 130.0f - running) * 0.5f;
  const float rise = math::rough_atan2(c.velocity.y, c.rise()) * kDegrees;
  return across - (ramp_up(c.s.pace, 16.0f, 22.0f) * 0.5f) * ramp_up(rise, 20.0f, 30.0f);
}

float speed_chance(const Attempt& c, MatchRandom& random, bool& with_the_ball) {
  if (c.header) return 0;
  if (static_cast<double>(c.ball_kmh) * 0.7 > static_cast<double>(c.kick_kmh))
    return ramp_down(c.kick_kmh, c.ball_kmh * 0.3f, c.ball_kmh * 0.7f) * 0.4f + 0.5f;
  if (behind(c.m.zone)) return 0;
  const KickSpeed possible = kick_speed(c.k, {30.0f, 120.0f}, c.s.kick.speed, random);
  with_the_ball = possible.with_the_ball;
  const float most = possible.limits.most;
  if (c.technique == 8) return 0;
  if (c.kick_kmh <= most * 0.7f) return 0.5f;
  return 0.5f - ramp_up(c.kick_kmh, most * 0.7f, most * 0.85f) * 0.5f;
}

// --- The four shares of quality.

// Hard and high kicks are less exact.
float quality_of_effort(const Attempt& c) {
  const float e = c.ability;
  const uint8_t request = c.k.clip_request;
  const float rise = math::crt_atan2(c.velocity.y, c.rise()) * kDegrees;
  if (c.k.action == kShot && !c.header) {
    float effort = ramp_up(c.s.kick.speed.power, 0.2f, 1.0f);
    const float high = math::table_sine(ramp_up(rise, 6.0f, 10.0f) * 90.0f, 1.0f);
    if (c.s.aimed_at_height) effort = std::fmax(effort, ramp_up(c.s.kick.speed.aim.y, kBallRadius, c.s.goal_height * 0.7f));
    if (request == 11) {
      const float angle = effort * 90.0f;
      return 1.0f - math::table_sine((angle <= 90.0f ? std::fmax(0.0f, angle) : 90.0f) * 0.4f, 1.0f);
    }
    if (request == 10) return (1.0f - effort * 0.25f) - high * 0.02f;
    return (1.0f - effort * 0.35f) - high * 0.04f;
  }
  const bool ground = in(request, 1, 3), driven = request == 7;
  const float from = driven ? e * 10.0f + 55.0f : e * 10.0f + 60.0f, to = ground ? e * 10.0f + 85.0f : e * 10.0f + 80.0f;
  float loss = ramp_up(c.kick_kmh, from, to);
  if (c.m.height_step == 0) loss = std::fmax(loss, ramp_up(rise, 20.0f, 30.0f));
  return 1.0f - loss * (clamped(1.0f - e * 0.95f) * (ground ? 0.3f : driven ? 0.4f : 0.375f));
}

// The movement: part of the body, technique, run, direction and a ball that is only just off the ground.
float quality_of_movement(const Attempt& c) {
  const Kicker& k = c.k;
  const float e = c.ability, lack = 1.0f - e;
  const bool full = c.m.swing != 0;
  float q = c.group == 0 ? 0.9f : c.group == 1 ? 0.88f : in(c.group, 2, 3) ? 0.86f : 1.0f;
  switch (c.technique) {
    case 1: q = q * 0.95f; break;
    case 5: q = q * 0.8f; break;
    case 6: q = q * 0.85f; break;
    case 7: case 11: q = q * 0.9f; break;
    case 8: q = q * 0.7f; break;
    default: break;
  }
  const int type = c.m.type;
  if (!of_short_hop(type) && !k.short_hop && (c.special || of_stretch(type) || of_reach(type)) && k.clip != 2545)
    q = q * (c.group <= 1 ? 0.95f : c.group == 3 ? 0.925f : 0.9f);

  const float turned = std::fabs(math::turn(math::wrapped_degrees(k.run_direction), k.facing_at_kick));
  const float round = ramp_up(c.aside, 50.0f, 100.0f);
  const float free_run = c.group > 3 ? 11.0f : round * (c.group == 0 ? 2.5f : c.group == 2 ? 11.0f : 5.0f) + 11.0f;
  float run = c.kmh(flat_length(k.run));
  if (run > free_run) run = ((28.0f - free_run) * k.run_effort) * 0.01f + free_run;
  const float twist = ramp_up(turned, 45.0f, 135.0f);
  q = q * (1.0f - (lack * 0.6f + 0.1f) * ramp_up(run, less(22.0f, twist, 8.5f), less(28.0f, twist, 6.0f)));

  if (in(c.technique, 0, 1) || in(c.technique, 9, 10)) {
    q = q * (1.0f - (twist * twist) * 0.3f);
  } else if (in(c.technique, 2, 7) || c.technique == 12) {
    if (behind(c.m.zone)) {
      q = q * static_cast<float>(static_cast<double>(e) * 0.3 + (full ? 0.2 : 0.3));
    } else if (c.m.zone == 4 || c.m.zone == 13) {
      const float loss = c.group == 2 ? lack * (full ? 0.15f : 0.1f) + 0.05f : lack * (full ? 0.1f : 0.05f);
      q = q * (1.0f - loss);
    }
  }

  if (in(c.technique, 0, 1)) {
    if (c.m.height_step == 9) q = q * (full ? 0.85f : 0.9f);
  } else if (in(c.technique, 2, 12) && c.s.kick.clip_touches == 1) {
    float height = c.s.kick.speed.path.point(1).position.y;
    if (c.short_hop) height = height - kBallWidth;
    const float low = ramp_down(height, 0.3260578f, 0.6521156f);
    float speed = c.kmh(flat_length(c.s.kick.speed.path.step(2, c.rate)));  // the step after the contact, unlike the other rules
    if (c.first_time_skill()) speed = speed * 0.85f;
    if (c.short_hop) speed = speed * 0.95f;
    const float fast = ramp_up(speed, 10.0f, c.group == 1 ? 40.0f : c.group == 0 ? 50.0f : 30.0f);
    q = q * (1.0f - ((fast * 0.9f + 0.1f) * (1.0f - low * low)) * (c.group == 1 ? 0.8f : c.group == 0 ? 0.4f : 0.6f));
  }
  return q;
}

// How the ball comes towards the foot: fast, across the run, off the ground.
struct BallQuality {
  float all = 1, height = 1;
};
BallQuality quality_of_ball(const Attempt& c) {
  if (c.s.kick.clip_touches != 1) return {};
  const float e = c.ability;
  float speed = c.meeting_speed();
  if (c.short_hop) speed = speed * 0.95f;
  float from = e * 15.0f + 15.0f, to = e * 15.0f + 50.0f;
  if (c.m.zone == 4 || c.m.zone == 13) {
    if (c.group == 0 || c.group == 3) from = from + 8.0f;
  } else if (in(c.m.zone, 6, 11)) {
    if (c.group == 3) from = from + 15.0f, to = to + 8.0f;
    if (c.group == 0) from = from + 12.0f, to = to + 6.0f;
    if (c.group == 1) from = from + 6.0f;
  }
  const float fast = ramp_up(speed, from, to);
  const float cross = std::fabs(math::turn(math::wrapped_degrees(c.k.run_direction), math::direction_degrees(c.ball_step)));
  const float along = ramp_down(cross, 55.0f - e * 20.0f, 130.0f - e * 20.0f);
  const float high = ramp_up(c.s.kick.speed.path.point(0).position.y, kBallWidth, 0.43474373f);
  const float turning = 1.0f - math::table_sine(along * 90.0f + 90.0f, 1.0f);
  const float lack = (1.0f - e) * 0.3f + 0.3f;
  const float awkward = turning * ((((1.0f - fast) * high + fast) * 0.8f) + 0.2f);
  const float twice = std::fmin(fast + fast, 1.0f);
  BallQuality q;
  q.all = (1.0f - math::table_sine(fast * 90.0f, 1.0f) * lack) * (1.0f - ((twice + twice) * awkward) * lack);
  q.height = (1.0f - (((1.0f - e) * 0.1f + 0.1f) * (1.0f - awkward)) * ramp_up(speed, 10.0f, 35.0f)) * q.all;
  return q;
}

float strength_share(const Attempt& c, uint8_t strength) {
  return 0.8f - ramp_up(static_cast<float>(c.k.abilities.strength - strength), -20.0f, 20.0f) * 0.4f;
}

// 0 to 1.5: opponents around the player.
float disturbance(const Attempt& c) {
  if (!is_open_play_kick(c.k.action)) return 0;
  float pressure = kick_pressure(c.k, c.s.kick, c.s.opponents);
  if (c.header) pressure = std::fmin(pressure * 1.5f, 1.0f);
  pressure = pressure * pressure;
  if (c.m.type == 110) pressure = pressure * 0.3f;
  if (c.header) {
    if (!c.s.duel_strength) return pressure;
    const float share = strength_share(c, *c.s.duel_strength);
    return (1.0f - share) * pressure + share * 1.5f;
  }
  float challenge = 0;
  if (const auto& o = c.s.challenger) {
    const int frames = static_cast<int>(c.rate);
    const float recent = o->tackling ? 1.0f : ramp_down(o->frames_since, static_cast<float>(frames / 6), static_cast<float>(frames));
    challenge = (strength_share(c, o->strength) * recent) * ramp_down(o->distance, 1.0f, 2.0f);
  }
  return ((1.0f - c.ability * 0.5f) * (pressure * 1.3f)) * (1.0f - challenge) + challenge * 1.5f;
}

// --- Exceptions by kind of kick (0x1408414A0).
void adjust(ErrorSize& r, const Attempt& c, float disturbed) {
  const Kicker& k = c.k;
  const auto special_cases = [&] {
    if (!is_open_play_kick(k.action)) {
      r.speed.limit = r.speed.limit * 0.1f;
      r.speed.chance = 0.5f;
      return;
    }
    if (is_header(k)) {
      if (of_early_touch(c.m.type)) {
        r.direction.limit = r.direction.limit * 0.9f;
        r.height.limit = r.height.limit * 0.1f;
        r.speed.limit = r.speed.limit * 0.1f;
        return;
      }
      switch (k.clip) {
        case 2082: case 2122: case 2123: case 2129: case 2131: case 2132: case 2145: case 2146: case 2170: case 2176: case 2180: case 2191: case 4243:
          r.height.chance = 1.0f;
          return;
        case 2092: case 2096: case 2108: case 2110: case 2113: case 2115: case 2116: case 2119: case 2121: case 2124: case 2134: case 2136:
        case 2147: case 2148: case 2155: case 2165: case 2166: case 2169: case 2172: case 2173: case 2179:
          r.height.chance = (r.height.chance + 1.0f) * 0.5f;
          return;
        default: break;
      }
      if (of_stretch(c.m.type) || c.m.type == 22) {
        r.height.chance = 1.0f;
        return;
      }
      const float calm = ramp_down(disturbed * disturbed, 0.2f, 1.0f) * 0.5f + 0.5f;
      r.height.chance = calm * r.height.chance + (1.0f - calm);
      return;
    }
    if (in(c.technique, 5, 6)) {
      if (k.clip_request == 8 && k.abilities.has(Skill::AcrobaticBackheel)) r.height.chance = 1.0f;
      else r.height.chance = k.abilities.has(Skill::Backheel) ? 0.7f : 0.9f;
    }
    switch (k.clip) {
      case 2428: case 2436: case 2579: r.height.chance = 1.0f; break;
      case 2474: case 2477: case 2617:
        if (or_default(k.motion, k.action).zone == 15) r.direction.chance = k.with_left ? 1.0f : 0.0f;  // not the corrected zone
        break;
      case 2554: r.direction.chance = k.with_left ? 1.0f : -1.0f; break;
      case 2563: case 2564: r.height.chance = r.height.chance * 0.2f + 0.8f; break;
      case 2592: case 2594: r.height.chance = 0.0f; break;
      case 2643: r.height.chance = r.height.chance * 0.25f + 0.75f; break;
      default: break;
    }
  };
  special_cases();
  if (c.s.exact_direction) r.direction.limit = 0;
}

// --- How fast a ball the foot can still meet (0x140840570).

// A share by the direction the ball comes from, 0 straight against the kick; straight lines between the points.
struct DirectionTable {
  float still = 1;  // for a ball without speed past the player
  std::array<float, 6> at{};
  std::array<float, 6> share{1};

  float operator()(float angle) const {
    if (angle < at.front()) return share.front();
    if (angle > at.back()) return share.back();
    for (size_t i = 0; i + 1 < at.size(); ++i)
      if (angle >= at[i] && at[i + 1] >= angle)
        return ((share[i + 1] - share[i]) * (ramp_up(angle, at[i], at[i + 1]) * 100.0f)) / 100.0f + share[i];
    return 1.0f;
  }
};
DirectionTable symmetric(float still, std::array<float, 3> at, std::array<float, 3> share) {
  return {still, {-at[0], -at[1], -at[2], at[2], at[1], at[0]}, {share[0], share[1], share[2], share[2], share[1], share[0]}};
}

DirectionTable direction_table(const Attempt& c, float disturbed) {
  const int zone = c.m.zone;
  const float cramped = c.cramped;
  if (in(zone, 0, 2) || in(zone, 15, 17)) {
    const float share = c.group == 0 ? 0.45f : c.group == 1 ? less(0.4f, cramped, 0.099999994f) : c.group == 2 ? 0.3f : of_diving_header(c.m.type) ? 0.5f : 0.6f;
    if (c.group <= 3) return symmetric(share, {150.0f, 100.0f, 45.0f}, {share, share, share});
  } else if (in(zone, 3, 4) || in(zone, 13, 14)) {
    if (c.group == 0) return symmetric(0.93f, {140.0f, 100.0f, 45.0f}, {0.6f, 0.8f, 0.95f});
    if (c.group == 1)
      return symmetric(less(0.9f, cramped, 0.099999964f), {140.0f, 100.0f, 45.0f},
                       {less(0.58f, cramped, 0.029999971f), less(0.78f, cramped, 0.13f), less(0.92f, cramped, 0.06999999f)});
    if (c.group == 2) return symmetric(0.75f, {140.0f, 100.0f, 45.0f}, {0.5f, 0.6f, 0.8f});
    if (c.group == 3 && of_diving_header(c.m.type) && in(zone, 13, 14)) return symmetric(0.5f, {120.0f, 80.0f, 45.0f}, {0.4f, 0.45f, 0.5f});
    if (c.group == 3)
      return symmetric(0.95f, {120.0f, 80.0f, 45.0f}, {0.75f - (disturbed <= 1.0f ? std::fmax(0.2f, disturbed) : 1.0f) * 0.1f, 0.9f, 0.95f});
  } else if (in(zone, 5, 12)) {
    if (c.group == 0) return symmetric(1.0f, {160.0f, 120.0f, 45.0f}, {0.8f, 0.95f, 1.0f});
    if (c.group == 1) return symmetric(1.0f, {155.0f, 110.0f, 45.0f}, {0.7f, 0.9f, 1.0f});
    if (c.group == 2) return symmetric(1.0f, {150.0f, 100.0f, 45.0f}, {0.7f, 0.9f, 1.0f});
    if (c.group == 3) return symmetric(1.0f, {120.0f, 80.0f, 45.0f}, {0.7f, 0.95f, 1.0f});
  }
  return {};
}

float ball_speed_tolerance(const Attempt& c, float disturbed) {
  const Kicker& k = c.k;
  const float run = math::wrapped_degrees(k.run_direction);
  float from = math::turn(run, math::wrapped_degrees(math::wrapped_degrees(math::direction_degrees(c.ball_step)) + 180.0f));
  float to = math::turn(run, c.heading);
  if (k.with_left) from = from * -1.0f, to = to * -1.0f;
  const float share = direction_table(c, disturbed)(math::turn(math::wrapped_degrees(to), math::wrapped_degrees(from)));

  const float climb = c.rate * c.ball_step.y;
  const float peak = ((climb * climb) * 0.5f) / 9.80665f + c.s.kick.speed.path.point(1).position.y;
  const float easier = ramp_up(peak, kBallWidth, 0.86948746f) * 5.0f;
  const float past = ramp_up(c.kmh(flat_length(c.ball_step - k.run)), 15.0f - easier, 20.0f - easier);

  // The higher the ball is met, the harder.
  const float first = c.group == 0 ? 0.95f : c.group == 1 ? 0.85f : c.group == 2 ? 0.8f : 1.0f;
  const float second = c.group == 0 ? 0.8f : c.group == 1 ? 0.7f : c.group == 2 ? 0.6f : 0.95f;
  const float low = c.group <= 2 ? 4.0f : 7.0f, high = c.group <= 2 ? 6.0f : 9.0f, step = c.m.height_step;
  const float reach = low <= step ? ((second - first) * (ramp_up(step, low, high) * 100.0f)) / 100.0f + first
                                  : (((step > 0.0f ? step / low : 0.0f) * 100.0f) * (first - 1.0f)) / 100.0f + 1.0f;

  float pace = k.run_kmh;
  if (pace > 11.0f && c.technique != 4 && c.technique != 7 && !c.header) pace = (k.run_effort * 17.0f) * 0.01f + 11.0f;
  const float loss = pace >= 18.0f ? (ramp_up(pace, 18.0f, 22.0f) * 100.0f) * -0.19999999f : ((pace > 0.0f ? pace / 18.0f : 0.0f) * 100.0f) * -0.01999998f;
  const float still = direction_table(c, disturbed).still;
  return (((loss / 100.0f + 1.0f) * reach) * ((1.0f - past) * still + past * share)) * (c.special || of_reach(c.m.type) ? 0.9f : 1.0f);
}

// --- The three ways to hit the ball badly.

float missed_by_ball_speed(const Attempt& c, float disturbed, float tolerance) {
  const float e = c.ability;
  std::array<float, 4> v{};  // km/h: from and to without ability, from and to with full ability; the middle two overlap
  switch (c.group) {
    case 0: v = {39.0f, 51.0f, 62.0f, 70.0f}; break;
    case 1: v = {less(36.0f, c.cramped, 13.0f), less(48.0f, c.cramped, 8.0f), less(56.0f, c.cramped, 11.0f), less(64.0f, c.cramped, 10.0f)}; break;
    case 2: v = {22.0f, 38.0f, 44.0f, 52.0f}; break;
    default: {
      const float d = clamped(disturbed), low = d * 23.0f, high = d * 20.0f;
      if (c.m.swing != 0) v = {57.0f - low, 65.0f - low, 77.0f - high, 85.0f - high};
      else v = {62.0f - low, 70.0f - low, 82.0f - high, 90.0f - high};
    }
  }
  const float from = ((v[1] - v[0]) * e + v[0]) * tolerance, to = ((v[3] - v[2]) * e + v[2]) * tolerance;
  const float fast = ramp_up(c.meeting_speed(), from, to), skill = ramp_up(e, 0.0f, 1.0f);
  switch (c.group) {
    case 0: return (0.85f - (skill * skill) * 0.2f) * fast;
    case 1: return (0.9f - (skill * skill) * 0.2f) * fast;
    case 2: return (0.95f - (skill * skill) * 0.2f) * fast;
    case 3: return (0.68f - (skill * skill) * 0.08f) * fast;
    default: return 0;
  }
}

float missed_across_the_run(const Attempt& c) {
  const Kicker& k = c.k;
  const float across = std::fabs(math::turn(math::wrapped_degrees(k.run_direction), c.heading));
  const float full_run = 24.0f - ramp_up(across, 45.0f, 90.0f) * 3.0f;
  const bool backspin = with_backspin(k.clip_request);
  float skill = c.technique == 7 ? c.ability * 0.4f : c.special ? c.ability * 0.8f : c.ability;
  const float lack = 1.0f - c.ability * 0.5f, round = ramp_up(c.aside, 50.0f, 100.0f);
  if (c.group > 3) return 0.0f * (1.0f - skill);
  const float free_run = round * (c.group == 0 ? 2.5f : c.group == 2 ? 11.0f : 5.0f) + 11.0f;
  float run = c.kmh(math::length(k.run));
  if (run > free_run) run = ((28.0f - free_run) * k.run_effort) * 0.01f + free_run;
  const float fast = ramp_up(run, 16.0f, full_run), from = 45.0f - (lack * 22.5f) * fast;
  const float to = c.group == 1 ? 135.0f - (lack * 50.0f) * fast : c.group == 2 ? 90.0f - (lack * 30.0f) * fast : 135.0f - (lack * 25.0f) * fast;
  const float wide = ramp_up(across, from, to);
  float base = 0, more = 0;
  switch (c.group) {
    case 0:
      base = (fast * lack) * (backspin ? 0.4f : 0.0f);
      more = (lack * (backspin ? 0.7f : 0.4f)) * fast - base;
      if (backspin) skill = skill * 0.8f;
      break;
    case 1:
      base = (fast * lack) * (backspin ? 0.6f : 0.0f);
      more = (lack * (backspin ? 0.9f : 0.8f)) * fast - base;
      skill = skill * (backspin ? 0.5f : 0.8f);
      break;
    case 2:
      base = (fast * lack) * (backspin ? 0.8f : 0.7f);
      more = backspin ? fast * lack - base : (lack * 0.9f) * fast - base;
      skill = skill * (backspin ? 0.3f : 0.5f);
      break;
    default:
      base = fast;  // as in the original: for headers the share itself, not scaled by the ability like the others
      more = (lack * 0.6f) * fast - (fast * lack) * 0.3f;
      skill = skill * 0.8f;
  }
  return (wide * more + base) * (1.0f - skill);
}

float missed_behind(const Attempt& c) {
  const bool full = c.m.swing != 0;
  float worst = 0, best = 0;
  switch (c.group) {
    case 0: worst = full ? 0.5f : 0.3f, best = full ? 0.2f : 0.05f; break;
    case 1:
      worst = full ? c.cramped * 0.3f + 0.6f : c.cramped * 0.4f + 0.4f;
      best = full ? c.cramped * 0.3f + 0.3f : c.cramped * 0.4f + 0.1f;
      break;
    case 2: worst = full ? 0.95f : 0.9f, best = full ? 0.75f : 0.6f; break;
    case 3: worst = full ? 0.4f : 0.2f, best = full ? 0.05f : 0.0f; break;
    default: break;
  }
  return worst - (worst - best) * c.ability;
}

ErrorRange range(float limit, float quality, float chance, float evenness) {
  return {(1.0f - quality) * limit, chance, ((1.0f - evenness) * 4.25f) * (1.0f - evenness) + 0.75f};
}
}  // namespace

ErrorSize kick_error_size(const Kicker& k, const Vec3& velocity, const KickErrorSetting& s, MatchRandom& random) {
  Attempt c{.k = k, .s = s, .velocity = velocity, .m = or_default(k.motion, k.action)};
  const KickType& type = kick_type(c.m.type);
  c.technique = type.technique, c.group = type.contact_group;
  c.header = c.technique <= 1, c.special = special_header(c.m.type);
  c.short_hop = of_short_hop(c.m.type) || of_early_touch(c.m.type) || k.short_hop;
  c.rate = s.kick.speed.world.steps_per_second;
  c.ball_step = s.kick.speed.path.step(1, c.rate);
  c.heading = math::direction_degrees(velocity);
  c.m.zone = zone_of_error(k, c.m, c.group, c.heading);
  c.ability = kick_ability(k, s.kick);
  c.ball_kmh = c.kmh(math::length(c.ball_step)), c.kick_kmh = c.kmh(math::length(velocity));
  c.cramped = cramped_by_speed(c);
  c.aside = std::fabs(math::turn(math::wrapped_degrees(k.run_direction), c.heading));

  ErrorSize r;
  const float to_side = side_chance(c), up = height_chance(c), faster = speed_chance(c, random, r.with_the_ball);
  const float effort = quality_of_effort(c), movement = quality_of_movement(c), even_movement = movement * 0.5f + 0.5f;
  const float skill = c.ability * 0.75f + 0.25f;
  float keep = 0.5f;  // techniques 5 and 6: the height suffers more
  if (in(c.technique, 5, 6)) {
    const bool safe = (k.clip_request == 8 && k.abilities.has(Skill::AcrobaticBackheel)) || (is_open_play_kick(k.action) && k.abilities.has(Skill::Backheel));
    keep = safe ? 0.7f : 0.9f;
  }
  const float for_height = keep * movement + (1.0f - keep);
  const bool back = behind(c.m.zone);
  const float for_speed = back ? even_movement * 0.3f : even_movement, evenness_of_speed = back ? (skill * even_movement) * 0.3f : skill * even_movement;
  const BallQuality ball = quality_of_ball(c);
  const float disturbed = disturbance(c), calm = 1.0f - disturbed * 0.4f;

  float speed_quality = mixed(effort, for_speed, ball.all, calm);
  if (k.action == kShot && in(c.group, 1, 2) && !back) speed_quality = speed_quality * 0.25f + 0.75f;
  r.direction = range(22.5f, mixed(effort, movement, ball.all, calm), to_side, mixed(effort, skill * movement, ball.all, calm));
  r.height = range(22.5f, mixed(effort, for_height, ball.height, calm), up, mixed(effort, skill * for_height, ball.all, calm));
  r.speed = range(0.3f, speed_quality, faster, mixed(effort, evenness_of_speed, ball.all, calm));
  adjust(r, c, disturbed);
  if (s.by_user && s.assisted) return r;

  const float tolerance = ball_speed_tolerance(c, disturbed);
  r.touch = std::fmin(tolerance, 1.0f - clamped(disturbed) * 0.8f);
  float chance = 0;
  Mishit mishit = Mishit::None;
  const auto worse = [&](Mishit kind, float p) {
    if (p > chance) mishit = kind, chance = p;
  };
  worse(Mishit::BallTooFast, missed_by_ball_speed(c, disturbed, tolerance));
  worse(Mishit::AcrossTheRun, missed_across_the_run(c));
  if (back) worse(Mishit::BehindTheBody, missed_behind(c));
  if (mishit == Mishit::BallTooFast) {  // rolled later, when the error is applied
    r.mishit = mishit, r.share = chance;
    return r;
  }
  const auto percent = static_cast<int32_t>(chance * 100.0f);
  if (random.chance(percent)) r.mishit = mishit, r.share = 1.0f;
  else if (random.chance(percent)) r.share = clamped(chance);
  return r;
}

}  // namespace pes::match
