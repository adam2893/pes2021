#include "match/ball_motion.h"

#include <algorithm>
#include <cmath>
#include <limits>

#include "math/crt_math.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
constexpr float kPi = 3.1415927f;
constexpr float kGravity = 9.80665f;
constexpr float kAirDensity = 1.293f;
constexpr float kBallArea = 0.037110474f;           // pi * radius^2
constexpr float kBallRadiusSquared = 0.01181263f;
constexpr float kMagnusSpeedCap = 23.61111f;        // 85 km/h
constexpr float kAirForceSpeedSquared = 7.7160487f;  // (10 km/h)^2: below it only gravity acts
constexpr float kRollingSpeed = 2.2222223f;         // 8 km/h
constexpr float kNoSpinInterval = 0.4f;
constexpr float kRaisedPitchHalfLength = 60.0f, kRaisedPitchHalfWidth = 39.7f, kRaisedPitchLowGround = -2.441314f;

float to_kmh(float metres_per_second) { return metres_per_second * 3.6f; }
float from_kmh(float kmh) { return kmh * 1000.0f / 3600.0f; }

// 0 at `from`, 1 at `to`, linear between.
float ramp_up(float x, float from, float to) {
  if (x <= from) return 0.0f;
  if (x >= to) return 1.0f;
  return (x - from) / (to - from);
}
// 1 at `from`, 0 at `to`; not 1 - ramp_up, which rounds differently.
float ramp_down(float x, float from, float to) {
  if (x <= from) return 1.0f;
  if (x >= to) return 0.0f;
  return (x - to) / (from - to);
}

// Truncation as the original CPU does it: an out-of-range value gives the smallest integer.
int32_t truncate(float v) {
  return v >= -2147483648.0f && v < 2147483648.0f ? static_cast<int32_t>(v) : std::numeric_limits<int32_t>::min();
}

Vec3 spin_of(const Vec3& angular_momentum) {
  return {kBallInverseInertia * angular_momentum.x, kBallInverseInertia * angular_momentum.y, kBallInverseInertia * angular_momentum.z};
}

// Gravity, drag and the sideways (Magnus) force, as an acceleration. Advances the no-spin timer.
Vec3 air_acceleration(BallState& ball, Vec3 spin, const BallConstants& c, float dt, bool simplified) {
  const Vec3 v = ball.velocity;
  const float horizontal_squared = v.z * v.z + v.x * v.x;
  if (horizontal_squared <= kAirForceSpeedSquared) return {0.0f, -kGravity, 0.0f};
  const float speed = std::sqrt(horizontal_squared);

  if (ball.no_spin) {
    ball.no_spin_time = dt + ball.no_spin_time;
    const int32_t interval = truncate(ball.no_spin_time / kNoSpinInterval);
    if (interval >= 0) spin = spin_of(ball.no_spin_sequence[static_cast<size_t>(interval) % ball.no_spin_sequence.size()]);
  }

  // The drag crisis: drag grows with speed up to the lower drag speed, falls up to the upper one, then grows again.
  const float upper = from_kmh(c.drag_speed_max), lower = from_kmh(c.drag_speed_min);
  float drag_speed = speed;
  if (speed > upper) drag_speed = ((lower - upper) + (lower - upper)) + speed;
  else if (speed > lower) drag_speed = (lower + lower) - speed;
  const float drag = c.air_resist_normal * -0.5f * kAirDensity * kBallArea * drag_speed;
  Vec3 a{drag * v.x + 0.0f, drag * v.y - kGravity, drag * v.z + 0.0f};
  if (simplified) return a;

  float magnus_speed;
  if (ball.no_spin) {
    magnus_speed = speed > from_kmh(c.non_spin_min) ? std::min(from_kmh(c.non_spin_max), speed) : 0.0f;
    magnus_speed *= c.non_spin_rate;
  } else {
    magnus_speed = ramp_up(speed, 0.0f, kMagnusSpeedCap) * kMagnusSpeedCap;
  }
  const float magnus = magnus_speed * c.magnus_rate * kPi * kPi * kBallRadiusSquared * kBallRadius;
  a.x += (v.z * spin.y - v.y * spin.z) * magnus;
  a.y += (v.x * spin.z - v.z * spin.x) * magnus;
  a.z += (v.y * spin.x - v.x * spin.y) * magnus;
  return a;
}

void rotate(Quaternion& q, const Vec3& spin, float spin_squared, float dt) {
  const float rate = std::sqrt(spin_squared);
  Vec3 axis = spin;
  if (rate != 0.0f) axis = {spin.x / rate, spin.y / rate, spin.z / rate};
  const float half_angle = rate * dt * 0.5f;
  const float s = math::crt_sin(half_angle), c = math::crt_cos(half_angle);
  const Vec3 r{axis.x * s, axis.y * s, axis.z * s};
  const Quaternion n{((q.z * r.y - q.y * r.z) + q.x * c) + q.w * r.x, ((q.x * r.z - q.z * r.x) + q.y * c) + q.w * r.y,
                     ((q.y * r.x - q.x * r.y) + q.z * c) + q.w * r.z, ((q.w * c - q.x * r.x) - q.y * r.y) - q.z * r.z};
  q = normalised(n);
}

float ground_height(const Vec3& p, bool raised_pitch) {
  if (raised_pitch && (std::fabs(p.x) > kRaisedPitchHalfLength || std::fabs(p.z) > kRaisedPitchHalfWidth)) return kRaisedPitchLowGround;
  return kBallRadius;
}

// Share of the horizontal speed kept per contact, by speed: stop, min and max are the three points of the curve.
float rolling_friction(const BallConstants& c, size_t surface, float speed_kmh) {
  const float low_speed = c.friction_roll_speed_min[surface];
  if (speed_kmh > low_speed) {
    const float t = ramp_up(speed_kmh, low_speed, c.friction_roll_speed_max[surface]);
    return (1.0f - t) * c.friction_roll_rate_min[surface] + t * c.friction_roll_rate_max[surface];
  }
  const float t = ramp_up(speed_kmh, c.friction_roll_speed_stop[surface], low_speed);
  return (1.0f - t) * c.friction_roll_rate_stop[surface] + t * c.friction_roll_rate_min[surface];
}

// Speed the ball gains at a bounce from the spin it arrives with.
struct SpinKick {
  Vec3 velocity;
  float bounce_add = 0;
  bool forward = false;  // the spin is ahead of the ball's speed (top spin)
};

SpinKick spin_kick(const BallConstants& c, size_t surface, const Vec3& arrival, const Vec3& spin, float horizontal_speed, float spin_blend,
                   float rolling_x, float rolling_z) {
  const float spin_rate = std::sqrt(spin.z * spin.z + spin.x * spin.x);
  // Unit vector of travel; its third component (up) is always 0 and stays in the sums because it decides the sign of a zero.
  float along_x = 0.0f, along_z = 1.0f, up = 0.0f;
  if (horizontal_speed >= 0.001f) {
    along_x = arrival.x / horizontal_speed;
    along_z = arrival.z / horizontal_speed;
    up = 0.0f / horizontal_speed;
  }
  const float across = along_x * -1.0f;
  const float up_term = up * 0.0f;
  const float spin_revs = spin_rate * 0.5f / kPi;
  // Spin about the axis across the travel direction (forward roll) and about the travel direction itself (side roll), in rev/s.
  const float forward = ((spin.z * -1.0f * along_x + up_term) + along_z * spin.x) * 0.5f / kPi;
  const float side = ((spin.z * -1.0f * along_z + up_term) + across * spin.x) * 0.5f / kPi;
  const float rolling = std::sqrt(rolling_z * rolling_z + rolling_x * rolling_x) * 0.5f / kPi;

  const float above_max = rolling - c.bound_roll_max;
  const float target = ((rolling - (above_max > 0.0f ? above_max : 0.0f)) - forward) * spin_blend + forward;
  const float keep = ramp_down(std::fabs(forward - target), 1.0f, 4.0f) * 0.5f + 0.5f;
  const float limit = c.roll_to_speed_max_roll;
  const auto limited = [limit](float v) { return v > limit ? limit : (-limit > v ? -limit : v); };
  const float forward_change = limited(forward - keep * target);
  const float side_change = limited(side * spin_blend);

  // A steep arrival turns more of the spin into speed.
  float steepness = c.roll_to_speed_speed_y_max;
  if (horizontal_speed != 0.0f) steepness = std::fabs(arrival.y) / horizontal_speed;
  const float base = c.roll_to_speed_speed_y_rate_base[surface];
  const float rate = (1.0f - base) * ramp_up(steepness, c.roll_to_speed_speed_y_min, c.roll_to_speed_speed_y_max) + base;
  const float max_speed = from_kmh(c.roll_to_speed_max_kph[surface]);
  const float forward_speed = rate * forward_change / limit * max_speed;
  const float side_speed = rate * side_change / limit * max_speed;

  SpinKick kick;
  kick.velocity = {forward_speed * along_x + side_speed * along_z, forward_speed * up + side_speed * up,
                   forward_speed * along_z + across * side_speed};
  const float t = ramp_up(spin_revs, c.roll_to_bound_roll_min, c.roll_to_bound_roll_max);
  kick.bounce_add = t * t * c.roll_to_bound_add;
  kick.forward = forward_change > 0.0f;
  return kick;
}

// The spin after a contact: a blend from the present spin to the one of a ball rolling at the speed it leaves with.
void spin_after_contact(Vec3& momentum, const BallConstants& c, size_t surface, const Vec3& leaving, float fall_kmh, float blend_xz) {
  const float lift = leaving.y * 0.0f;
  float target_x = (leaving.z - lift) / kBallRadius;
  const float target_y = (leaving.x * 0.0f - leaving.z * 0.0f) / kBallRadius;
  float target_z = (lift - leaving.x) / kBallRadius;
  const float squared = target_z * target_z + target_x * target_x;
  float scale = 1.0f;
  if (squared * 0.5f * 0.5f / kPi / kPi > c.bound_roll_max * c.bound_roll_max)
    scale = c.bound_roll_max / (std::sqrt(squared) * 0.5f / kPi);
  momentum.x = (target_x * scale * kBallInertia - momentum.x) * blend_xz + momentum.x;
  momentum.z = (target_z * scale * kBallInertia - momentum.z) * blend_xz + momentum.z;

  const float t = ramp_up(fall_kmh, c.bound_to_rotation_speed_min_y[surface], c.bound_to_rotation_speed_max_y[surface]);
  const float base_y = t * c.bound_to_rotation_add_rate_y[surface] + c.bound_to_rotation_base_y[surface];
  const float change_y = target_y * kBallInertia - momentum.y;
  const float strong = base_y * 2.5f;
  const float blend_y = (base_y - strong) * (ramp_up(std::fabs(change_y), 0.0f, 0.01f) * 100.0f) / 100.0f + strong;
  momentum.y = change_y * (blend_y > 1.0f ? 1.0f : (0.0f > blend_y ? 0.0f : blend_y)) + momentum.y;
}

// Bounce or roll: new velocity and momentum for a ball that reached the ground in this step. `start` is the state before the step, `spin`
// its spin.
void touch_ground(BallState& ball, const BallState& start, const Vec3& spin, const BallConstants& c, size_t surface, float ground, float dt,
                  bool simplified) {
  const Vec3 arrival = start.velocity;
  const float horizontal_speed = std::sqrt(arrival.x * arrival.x + arrival.z * arrival.z);
  const float horizontal_kmh = to_kmh(horizontal_speed);
  const bool rolling = start.position.y == ground && horizontal_speed < kRollingSpeed;
  ball.position.y = ground;
  ball.no_spin = false;

  Vec3 v = ball.velocity;
  const float down_kmh = to_kmh(std::fabs(v.y));
  float bounce = c.bound_rate[surface];
  float friction = rolling_friction(c, surface, to_kmh(std::sqrt(v.x * v.x + v.z * v.z)));

  // Grounder: a fast, flat ball now and then skids and stays low. The position, not a random number, decides.
  if (horizontal_kmh >= c.grounder_speed && (arrival.y == 0.0f || -(horizontal_speed / arrival.y) > c.grounder_c_tan) &&
      truncate(start.position.x * 1000.0f) % c.grounder_prob[surface] == 0) {
    const float millimetres = std::fabs(start.position.z) * 1000.0f;
    const float strength = (millimetres - static_cast<float>(truncate(millimetres))) * 0.3f;
    friction *= strength * 100.0f * (1.0f - c.grounder_friction_rate) / 100.0f + c.grounder_friction_rate;
    v.y -= horizontal_speed * c.grounder_bound_y_add * (1.0f - strength);
  }

  Vec3 kick;
  float kick_rate = 1.0f;
  if (!simplified) {
    friction *= 1.0f - c.bound_check_friction_add_rate[surface] / 100.0f *
                           ramp_up(down_kmh, c.bound_friction_speed_min, c.bound_friction_speed_max);
    bounce *= c.bound_check_bound_add_rate[surface] / 100.0f * ramp_down(down_kmh, c.bound_bound_speed_min, c.bound_bound_speed_max) + 1.0f;
    kick_rate = 1.0f - static_cast<float>(c.bound_check_rotation_dec_rate) / 100.0f *
                           ramp_up(down_kmh, c.bound_rotation_speed_min, c.bound_rotation_speed_max);
    const float fall_kmh = -to_kmh(arrival.y);
    float spin_blend = ramp_up(fall_kmh, c.bound_to_rotation_speed_min_xz[surface], c.bound_to_rotation_speed_max_xz[surface]) *
                           c.bound_to_rotation_add_rate_xz[surface] +
                       c.bound_to_rotation_base_xz[surface];
    bool top_spin = false;
    if (!rolling) {
      const float per_radius = friction / kBallRadius;
      const SpinKick k = spin_kick(c, surface, arrival, spin, horizontal_speed, spin_blend, per_radius * v.z / friction,
                                   per_radius * (0.0f - v.x) / friction);
      kick = k.velocity;
      bounce += k.bounce_add;
      top_spin = k.forward;
    }
    const Vec3 leaving{kick.x * kick_rate + v.x * friction, kick.y * kick_rate + friction * 0.0f, kick.z * kick_rate + v.z * friction};
    spin_after_contact(ball.angular_momentum, c, surface, leaving, fall_kmh, rolling || top_spin ? 1.0f : spin_blend);

    // The slowest fall a contact at this speed counts as.
    const float least = from_kmh(horizontal_kmh * c.natural_bound_a[surface] + c.natural_bound_b);
    if (dt > 0.0f) v.y = -least < v.y ? -least : v.y;
    else v.y = least > v.y ? least : v.y;
  }

  float slide_y, bounce_xz;  // both always 0; they decide the sign of a zero
  if (dt > 0.0f) {
    v = {v.x * friction, v.y * -bounce, v.z * friction};
    slide_y = friction * 0.0f;
    bounce_xz = -bounce * 0.0f;
    kick = {kick.x * kick_rate, kick.y * kick_rate, kick.z * kick_rate};
  } else {
    v = {v.x / friction, v.y / bounce, v.z / friction};
    slide_y = 0.0f / friction;
    bounce_xz = 0.0f / bounce;
    kick = {kick.x / kick_rate, kick.y / kick_rate, kick.z / kick_rate};
  }
  const float stop = from_kmh(c.stop_speed);
  if (stop * stop > v.z * v.z + v.x * v.x) v.x = slide_y = v.z = 0.0f;
  ball.velocity = {kick.x + (v.x + bounce_xz), kick.y + (slide_y + v.y), kick.z + (v.z + bounce_xz)};
}
}  // namespace

Quaternion normalised(const Quaternion& q) {
  const float squared = ((q.x * q.x + q.y * q.y) + q.z * q.z) + q.w * q.w;
  if (squared == 0.0f) return {};
  const float norm = std::sqrt(squared);
  return norm > 0.0f ? Quaternion{q.x / norm, q.y / norm, q.z / norm, q.w / norm} : q;
}

void step_ball(BallState& ball, const BallConstants& constants, float dt, const BallStepOptions& options) {
  const BallState start = ball;
  const Vec3& p = start.position;
  const Vec3& v = start.velocity;
  const Vec3 w = spin_of(start.angular_momentum);
  const float spin_squared = (w.y * w.y + w.x * w.x) + w.z * w.z;
  const bool moving = p.y > kBallRadius || spin_squared > 0.0f || (v.x * v.x + v.y * v.y) + v.z * v.z > 0.0f;
  if (moving) {
    const Vec3 a = air_acceleration(ball, w, constants, dt, options.simplified);
    ball.velocity = {a.x * dt + v.x, a.y * dt + v.y, a.z * dt + v.z};
    ball.position = {dt * ball.velocity.x + p.x, dt * ball.velocity.y + p.y, dt * ball.velocity.z + p.z};
  }
  if (options.update_rotation) rotate(ball.rotation, w, spin_squared, dt);

  const float ground = ground_height(ball.position, options.raised_pitch);
  if (moving && ground > ball.position.y) {
    const size_t surface = start.surface >= 0 && start.surface < kPitchSurfaces ? static_cast<size_t>(start.surface) : 1;
    touch_ground(ball, start, w, constants, surface, ground, dt, options.simplified);
  } else {
    ball.velocity = {(ball.position.x - p.x) / dt, (ball.position.y - p.y) / dt, (ball.position.z - p.z) / dt};
  }

  if (options.launch_step && v.y * dt + p.y >= kBallRadius) {
    ball.position = {v.x * dt + p.x, v.y * dt + p.y, v.z * dt + p.z};
    ball.velocity = v;
  }
}

std::vector<BallState> simulate_ball(BallState ball, const BallConstants& constants, float steps_per_second, bool launched, int steps,
                                     bool raised_pitch) {
  std::vector<BallState> states;
  states.reserve(static_cast<size_t>(std::max(steps, 0)));
  for (int i = 0; i < steps; ++i) {
    step_ball(ball, constants, 1.0f / steps_per_second, {.launch_step = launched && i == 0, .raised_pitch = raised_pitch});
    states.push_back(ball);
  }
  return states;
}

BallSeen see_ball(const Vec3& before, const BallState& point, float steps_per_second) {
  const Vec3 way{point.position.x - before.x, point.position.y - before.y, point.position.z - before.z};
  return {point.position, {steps_per_second * way.x, steps_per_second * way.y, steps_per_second * way.z}, normalised(point.rotation)};
}

}  // namespace pes::match
