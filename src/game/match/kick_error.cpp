#include "match/kick_error.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/ball_launch.h"
#include "match/ball_motion.h"
#include "match/foot_contact.h"
#include "math/angle.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;
using math::table_sine;

constexpr float kDegrees = 57.295776f, kBallWidth = 0.21737187f;

float level_length(const Vec3& v) { return std::sqrt(v.z * v.z + v.x * v.x); }
float to_kmh(float metres_per_frame, float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f * metres_per_frame; }
float to_step(float kmh, float rate) { return kmh * 1000.0f / (rate * 3600.0f); }
float rise_of(const Vec3& v) { return math::rough_atan2(v.y, level_length(v)) * kDegrees; }
float sign(bool positive) { return positive ? 1.0f : -1.0f; }
Vec3 flight(float heading, float rise, float speed) {
  const float level = table_sine(rise + 90.0f, 1.0f) * speed;
  return {table_sine(heading, 1.0f) * level, table_sine(rise, 1.0f) * speed, table_sine(heading + 90.0f, 1.0f) * level};
}

// The kick on its way from the plan to what happens.
struct Spoiling {
  const Kicker& k;
  const KickErrorSetting& s;
  const PlannedKick& plan;
  ErrorSize size;
  MatchRandom& random;
  KickMotion m = or_default(k.motion, k.action);
  int group = kick_type(m.type).contact_group;
  float rate = s.kick.speed.world.steps_per_second;

  float heading = math::direction_degrees(plan.velocity), rise = rise_of(plan.velocity), speed = math::length(plan.velocity);
  // With offsets of its own the foot meets the ball off the middle; the other errors change the flight and the offsets follow from that.
  bool own_offset = false;
  BallOffset offset{};
  float turn = 0, tilt = 0, power = 1;

  bool roll(float chance) { return random.chance(static_cast<int32_t>(chance * 100.0f)); }
  float share(int32_t limit) { return static_cast<float>(random.below(limit)); }
  // From the bell curve, not less than the size's share of the limit.
  float drawn(const ErrorRange& r, float least_share) {
    const float off = std::fabs(static_cast<float>(random.bell(r.width, 0.0f)) - 50.0f);
    return (off * ((1.0f - least_share) * r.limit)) / 50.0f + r.limit * least_share;
  }
  void aside(float degrees) { heading = math::wrapped_degrees(math::wrapped_degrees(heading) + degrees); }

  void badly_hit();
  void met_too_fast();
  void off_target();
  float drawn_direction(float& side);
};

// Across the run or behind the body: the direction always goes wrong.
void Spoiling::badly_hit() {
  const float off = (0.5f - (share(1000) * 0.5f) / 1000.0f) * 90.0f;
  const float turned = std::fmax(size.direction.limit, 8.0f) * table_sine(off + 90.0f, 1.0f);
  aside(sign(roll(size.direction.chance)) * turned);
  const float raised = drawn(size.height, 0.0f);
  rise = sign(roll(size.height.chance)) * raised + rise;
  const float faster = drawn(size.speed, size.share);
  speed = (sign(roll(size.speed.chance)) * faster + 1.0f) * speed;
}

// The ball was too fast: the foot misses the middle. When all rolls fail nothing happens and the usual error is left.
void Spoiling::met_too_fast() {
  const BallPath& path = s.kick.speed.path;
  const float climb = rate * path.step(1, rate).y;
  const float peak = ((climb * climb) * 0.5f) / 9.80665f + path.point(1).position.y, high = ramp_up(peak, kBallWidth, 0.43474373f);
  const bool height_first = random.chance(static_cast<int32_t>(high * 50.0f));  // the first miss leaves less room for the second
  const float loose = ramp_down(size.touch, 0.2f, 1.0f), taller = m.height_step < 9 ? 1.25f : 1.5f;
  const std::array<float, 3> to_side{loose * 0.14f + 0.16f, loose * 0.1f + 0.11f, loose * 0.06f + 0.06f};
  std::array<float, 3> up{(loose * 0.15f) * high + 0.1f, (loose * 0.06f) * high + 0.06f, (loose * 0.03f) * high + 0.03f};
  if (kick_type(m.type).technique <= 1)
    for (float& v : up) v = v * taller;

  const auto percent = static_cast<int32_t>(size.share * 100.0f);
  const auto miss = [&](const std::array<float, 3>& sizes, float chance, float used) {
    float most = sizes[2], least = 0;
    if (random.chance(percent)) most = sizes[0], least = sizes[1], own_offset = true;
    else if (random.chance(percent)) most = sizes[1], least = sizes[2], own_offset = true;
    least = std::fmax(least - used, 0.0f);
    const float v = (share(1001) * (most - least)) / 1000.0f + least;
    return sign(roll(chance)) * v;
  };
  // A foot below the middle lifts the ball.
  if (height_first) {
    offset.up = miss(up, size.height.chance, 0.0f) * -1.0f;
    offset.side = miss(to_side, size.direction.chance, std::fabs(offset.up));
  } else {
    offset.side = miss(to_side, size.direction.chance, 0.0f);
    offset.up = miss(up, size.height.chance, std::fabs(offset.side)) * -1.0f;
  }
  if (!own_offset) {
    size.mishit = Mishit::None, size.share = 0;
    return;
  }
  const auto up_to = [&](float limit, float side) { return ((share(1001) * limit) / 1000.0f * size.share) * side; };
  const float turn_side = sign(random.chance(50));
  turn = up_to(5.0f, turn_side);
  const float tilt_side = sign(random.chance(50));
  tilt = up_to(5.0f, tilt_side);
  const float power_side = sign(roll(size.speed.chance));
  power = up_to(0.1f, power_side) + 1.0f;
}

// Degrees. A shot at the outer half of the goal is spared an error that would take it past the post: such errors are drawn again.
float Spoiling::drawn_direction(float& side) {
  float error = drawn(size.direction, size.share);
  side = sign(roll(size.direction.chance));
  const float outer = s.goal_half_width * 0.5f;
  if (s.exact_direction) return 0;
  if (k.action != kShot || s.aimed_at_height || std::fabs(plan.aim.z) <= outer || behind(m.zone)) return error;

  const BallPath& path = s.kick.speed.path;
  const float effort = ramp_up(s.kick.speed.power, 0.2f, 1.0f);
  const float quick = ramp_up(level_length(path.step(2, rate)), to_step(30.0f, rate), to_step(50.0f, rate));
  Vec3 inner = plan.aim;
  inner.z = (outer - std::fmin(1.0f, (effort * 0.5f + 0.5f) + quick) * 1.8f) * sign(plan.aim.z >= 0.0f);
  const Vec3& from = path.point(0).position;
  const float room = std::fabs(math::turn(math::direction_degrees(plan.aim - from), math::direction_degrees(inner - from)));
  const float outward = sign(plan.aim.z * plan.aim.x >= 0.0f);
  for (int again = 0; side == outward && error > room; ++again) {
    if (again > 5) return room;
    error = (std::fabs(static_cast<float>(random.bell(size.direction.width, 0.0f)) - 50.0f) * size.direction.limit) / 50.0f;
    side = sign(roll(size.direction.chance));
  }
  return error;
}

// The error of every kick: a little off in direction, height and speed.
void Spoiling::off_target() {
  float side = 0;
  const float turned = drawn_direction(side);
  aside(side * turned);

  float raised = drawn(size.height, size.share);
  const float up = sign(roll(size.height.chance));
  const uint8_t request = k.clip_request;
  if (s.kick.speed.path.point(0).position.y < kBallWidth && (in(request, 9, 10) || in(request, 12, 14)) && up < 0.0f) raised = raised * 0.5f;
  rise = up * raised + rise;
  if (request == 11 && m.height_step <= 1) {  // on the run such a kick stays lower
    const bool skilled = k.abilities.has(Skill::LowDrivenShot);
    const float fast = ramp_up(to_kmh(level_length(k.run), rate), skilled ? 16.0f : 11.0f, skilled ? 22.0f : 19.0f);
    float part = share(static_cast<int32_t>(std::fmin(fast * 2001.0f, 1001.0f))) / 1000.0f;
    if (group != 2 && m.type != 38 && !in(m.type, 106, 107) && fast >= 1.0f) part = 1.0f;
    rise = rise * (1.0f - (fast * 0.3f) * part);
  }
  const float faster = drawn(size.speed, size.share);
  speed = (sign(roll(size.speed.chance)) * faster + 1.0f) * speed;
}

// A ball that bounces off the foot, turned towards `velocity`: `straight` times its own way (`way`, a unit vector) is taken off first.
Rebound off_the_foot(const Vec3& ball_velocity, const Vec3& way, const Vec3& velocity, float straight, const BallPath& path) {
  const Vec3 n = math::unit((-straight) * way + math::unit(velocity));
  const Vec3 spin = kBallInverseInertia * path.point(1).angular_momentum;
  return rebound(n, n, ball_velocity, {}, 0.8f, 0.4f, 1.0f, 0.2f, spin);
}

// How much of its own way back a ball keeps so that it bounces off in the direction of `velocity`: 1 to 1.5.
float straightness(const Vec3& ball_velocity, const Vec3& velocity, const BallPath& path) {
  const float heading = math::direction_degrees(velocity);
  const Vec3 way = math::unit(ball_velocity);
  const float a = math::turn(heading, math::direction_degrees(off_the_foot(ball_velocity, way, velocity, 1.0f, path).velocity));
  const float b = math::turn(heading, math::direction_degrees(off_the_foot(ball_velocity, way, velocity, 1.5f, path).velocity));
  if (std::fabs(a) < 0.01f) return 1.0f;
  if (std::fabs(b) < 0.01f) return 1.5f;
  if (std::fabs(a - b) < 0.01f) return 1.0f;
  if (a * b > 0.0f) return std::fabs(b) > std::fabs(a) ? 1.0f : 1.5f;
  const float part = a / (a - b);
  return (((part <= 1.0f ? std::fmax(0.0f, part) : 1.0f) * 100.0f) * 0.5f) / 100.0f + 1.0f;
}
void lose_balance(Kicker& k, const Stumble& stumble) { k.clip = stumble.clip, k.clip_known = stumble.clip_known, k.clip_request = 15; }
}  // namespace

SpoiledKick add_kick_error(Kicker k, const PlannedKick& plan, KickErrorSetting s, const std::optional<Stumble>& stumble, MatchRandom& random) {
  Spoiling e{k, s, plan, kick_error_size(k, plan.velocity, s, random), random};
  SpoiledKick out{.spin = plan.spin, .with_the_ball = e.size.with_the_ball};
  k.with_the_ball = k.with_the_ball || out.with_the_ball;
  const float heading = e.heading, rise = e.rise, speed = e.speed;
  if (e.size.mishit == Mishit::BallTooFast) e.met_too_fast();
  if (e.size.mishit == Mishit::AcrossTheRun || e.size.mishit == Mishit::BehindTheBody) e.badly_hit();
  if (e.size.mishit == Mishit::None) e.off_target();
  out.mishit = e.size.mishit;

  uint8_t clip_touches = s.kick.clip_touches;
  if (stumble) lose_balance(k, *stumble), clip_touches = stumble->clip_touches, s.pace = stumble->pace;

  out.velocity = flight(e.heading, e.rise, e.speed);
  const bool low = in(k.clip_request, 1, 3) || k.clip_request == 7 || k.clip_request == 14;
  if (is_open_play_kick(k.action) && out.mishit != Mishit::BallTooFast && low) out.velocity.y = std::fmin(out.velocity.y, 20000.0f / (e.rate * 3600.0f));
  out.no_spin = plan.no_spin && out.mishit == Mishit::None;

  if (clip_touches <= 1 && !out.no_spin) {
    const BallPath& path = s.kick.speed.path;
    FootStroke stroke{.velocity = e.rate * plan.velocity};
    const float turn = math::turn(heading, e.heading), tilt = math::turn(math::wrapped_degrees(rise), math::wrapped_degrees(e.rise));
    stroke.power = (e.speed / speed) * 0.25f + 0.75f;
    const float turn_part = random.chance(50) ? -0.1f : 0.1f, tilt_part = random.chance(50) ? -0.1f : 0.1f;
    // Where the foot has to meet the ball for this error.
    const float down = math::wrapped_degrees(tilt * 0.6f), round = math::wrapped_degrees(turn * 0.8f);
    const float level = table_sine(down + 90.0f, 1.0f) * 1.0f + table_sine(down, 1.0f) * 0.0f;
    stroke.offset = {table_sine(round, 1.0f) * level + table_sine(round + 90.0f, 1.0f) * 0.0f, table_sine(down + 90.0f, 1.0f) * 0.0f - table_sine(down, 1.0f) * 1.0f};

    BallOffset most = offset_limit(e.m, path, s.kick.speed.world, s.pace);
    const float least = 1.0f - kick_ability(k, s.kick) * 0.25f, scale = (e.share(1001) * (1.0f - least)) / 1000.0f + least;
    most = {most.side * scale, most.up * scale};
    const auto within = [](float v, float limit) { return v > limit ? limit : -limit > v ? -limit : v; };
    stroke.offset = {within(stroke.offset.side, most.side), within(stroke.offset.up, most.up)};
    stroke.turn = turn_part * turn, stroke.tilt = tilt_part * tilt;
    if (e.own_offset) stroke.offset = e.offset, stroke.turn = e.turn, stroke.tilt = e.tilt, stroke.power = e.power;

    // Spin the ball brought along and keeps.
    const Vec3 way = path.step(1, e.rate);
    const Vec3 ball_spin = relative_spin(off_the_foot(e.rate * way, math::unit(way), plan.velocity, 1.0f, path).spin, heading);
    const float kept_share = e.group == 1 ? 0.6f : e.group == 2 ? 0.2f : 1.0f;
    const Vec3 kept{ball_spin.x * kept_share, ball_spin.y * kept_share, ball_spin.z * kept_share};

    if (out.mishit == Mishit::AcrossTheRun || out.mishit == Mishit::BehindTheBody) {  // near the edge in one way or the other
      const auto edge = [&](float limit) { return (e.share(201) / 1000.0f + 0.8f) * limit; };
      const auto rest = [&](float limit, float used) {
        const float from = std::fmax(limit * 0.8f, limit - used);
        return (e.share(1001) / 1000.0f) * (limit - from) + from;
      };
      BallOffset size;
      if (random.chance(50)) size.side = edge(most.side), size.up = rest(most.up, size.side);
      else size.up = edge(most.up), size.side = rest(most.side, size.up);
      stroke.offset = {size.side * sign(stroke.offset.side >= 0.0f), size.up * sign(stroke.offset.up >= 0.0f)};
    }

    const auto struck = [&](const Vec3& kept_spin) {
      stroke.spin = plan.spin - kept_spin;
      const StruckBall ball = strike(stroke);
      out.velocity = {ball.velocity.x / e.rate, ball.velocity.y / e.rate, ball.velocity.z / e.rate};
      out.spin = kept_spin + ball.spin;
    };
    struck(kept);
    out.off_centre = std::sqrt((stroke.offset.up * stroke.offset.up + stroke.offset.side * stroke.offset.side) + 0.0f);

    // Not back across the run: then the foot meets the other side of the ball.
    const float run = math::wrapped_degrees(k.run_direction), planned = math::turn(run, heading), now = math::turn(run, math::direction_degrees(out.velocity));
    if (now * planned < 0.0f && std::fabs(planned) > 100.0f && std::fabs(now) > 100.0f) {
      stroke.offset.side = stroke.offset.side * -1.0f;
      struck(kept);
    }

    // A weak kick cannot be slower than the ball that bounces off the foot.
    const Vec3& coming = path.velocity;
    const Rebound bounced = off_the_foot(coming, math::unit(coming), out.velocity, straightness(coming, out.velocity, path), path);
    const KickSpeed possible = kick_speed(k, {0.0f, 150.0f}, s.kick.speed, random);
    out.with_the_ball = out.with_the_ball || possible.with_the_ball;
    const float wanted = to_kmh(math::length(plan.velocity), e.rate);
    const float reached = wanted <= possible.limits.most ? std::fmax(possible.limits.least, wanted) : possible.limits.most;
    const float bounce = math::length(bounced.velocity) * 3.6f;
    if (bounce > reached) {
      out.spin = relative_spin(bounced.spin, math::direction_degrees(out.velocity));
    } else if (bounce > 15.0f) {  // the kick adds only what is missing
      stroke.velocity = ((reached - bounce) * 0.2777778f) * math::unit(plan.velocity);
      struck(relative_spin(bounced.spin, math::direction_degrees(out.velocity)));
      out.velocity = Vec3{bounced.velocity.x / e.rate, bounced.velocity.y / e.rate, bounced.velocity.z / e.rate} + out.velocity;
      if ((out.spin.y * out.spin.y + out.spin.x * out.spin.x) + out.spin.z * out.spin.z > 64.0f) out.spin = 8.0f * math::unit(out.spin);
    }
  }

  out.turned = math::turn(heading, math::direction_degrees(out.velocity));
  out.raised = rise_of(out.velocity) - rise;
  out.faster = math::length(out.velocity) - speed;
  return out;
}

LimitedKick limit_spoiled_kick(const Kicker& k, const Vec3& velocity, const KickErrorSetting& s, MatchRandom& random) {
  const KickMotion m = or_default(k.motion, k.action);
  if (m.type < 0 || m.type > kKickTypes) return {velocity};
  LimitedKick out;
  const float rate = s.kick.speed.world.steps_per_second, level = level_length(velocity);
  float speed = to_kmh(math::length(velocity), rate), heading = math::direction_degrees(velocity);
  if (m.type != 86) {
    const float most = kick_type(m.type).technique > 1 ? 45.0f : m.height_step >= 9 ? 180.0f : 90.0f;
    const float turned = math::turn(math::wrapped_degrees(k.facing_at_kick), heading);
    heading = math::wrapped_degrees((turned <= most ? std::fmax(-most, turned) : most) + k.facing_at_kick);
  }
  float rise = math::rough_atan2(velocity.y, level) * kDegrees;
  if (level != 0.0f) {
    const RiseLimits limits = rise_limits(k, s.kick.speed.path, s.kick.speed.world);
    rise = rise <= limits.most ? std::fmax(limits.least, rise) : limits.most;
  }
  if (k.action != kShot || is_header(k)) {
    KickSpeed possible = kick_speed(k, {}, s.kick.speed, random);
    out.with_the_ball = possible.with_the_ball;
    float least = possible.limits.least;
    const float most = possible.limits.most, ball = to_kmh(math::length(s.kick.speed.path.velocity) / rate, rate), keeps = ball * 0.9f;
    if (keeps > least) {  // a fast ball cannot be slowed down much
      const float ability = kick_ability(k, s.kick);
      if (is_header(k) && m.swing == 1) {
        const float against = std::fabs(math::turn(math::direction_degrees(s.kick.speed.path.step(0, rate)), math::wrapped_degrees(k.run_direction)));
        least = ((ball * 0.7f - least) * (ramp_down(against, 60.0f, 120.0f) * 100.0f)) / 100.0f + least;
        if (k.action == kLongPass && s.to_goalkeeper) {
          const float wide = (ramp_up(ball, 30.0f, 60.0f) * 22.0f) * ramp_down(against, 80.0f, 135.0f);
          const float off = static_cast<float>(random.below(100)) / 100.0f * wide;
          heading = math::wrapped_degrees(heading + sign(random.chance(50)) * off);
        }
      }
      least = ((least - keeps) * (ability * 100.0f)) / 100.0f + keeps;
      if (most * 0.9f <= least) least = most * 0.9f;
    }
    speed = speed <= most ? std::fmax(least, speed) : most;
  }
  out.velocity = flight(heading, rise, speed * 1000.0f / (rate * 3600.0f));
  return out;
}

FootKick kick_with_foot(const Kicker& kicker, const PlannedKick& plan, const KickErrorSetting& s, const Touch& touch, const std::optional<Stumble>& stumble,
                        MatchRandom& random) {
  FootKick out{.kick = {.velocity = plan.velocity, .spin = plan.spin, .no_spin = plan.no_spin}};
  int touches = s.kick.clip_touches;
  if (kicker.action == 65 ? !touch.exempt : touches - 1 == touch.number) {
    out.spoiled = true;
    out.kick = add_kick_error(kicker, plan, s, stumble, random);
    Kicker k = kicker;
    if (stumble) lose_balance(k, *stumble), touches = stumble->clip_touches;
    k.with_the_ball = k.with_the_ball || out.kick.with_the_ball;
    const LimitedKick limited = limit_spoiled_kick(k, out.kick.velocity, s, random);
    out.kick.velocity = limited.velocity, out.kick.with_the_ball = out.kick.with_the_ball || limited.with_the_ball;
  }
  // The original compares unsigned: a movement without any touch also counts on.
  out.next_touch = touch.number + (is_open_play_kick(kicker.action) && static_cast<uint32_t>(touches - 1) > static_cast<uint32_t>(touch.number));
  if (kicker.action == kShortPass || kicker.action == kLongPass) {
    const KickMotion m = or_default(kicker.motion, kicker.action);
    if (m.type == 31) out.pass = 0;
    else if (m.type == 101) out.pass = 1;
    else if (kick_type(m.type).technique == 11) out.pass = 2;
  }
  return out;
}

}  // namespace pes::match
