#include "match/ball_launch.h"

#include <algorithm>
#include <cmath>

#include "math/angle.h"
#include "math/crt_math.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::direction_degrees;
using math::length;
using math::table_sine;
using math::unit;

constexpr float kPi = 3.1415927f, kTurn = 6.2831855f, kDegreesPerRadian = 57.295776f;
constexpr float kMostSpinTransfer = 8.0f;  // revolutions per second

float dot(const Vec3& a, const Vec3& b) { return (a.x * b.x + a.y * b.y) + a.z * b.z; }
Vec3 scaled(const Vec3& v, float s) { return {v.x * s, v.y * s, v.z * s}; }

struct Arrival {
  Vec3 ball_velocity, body_velocity, spin;
};
Arrival arrival(const BodyContact& contact, const BallPath& path, const BallWorld& world) {
  const float rate = world.steps_per_second;
  return {rate * path.step(1, rate), rate * contact.body_velocity, kBallInverseInertia * path.point(1).angular_momentum};
}

// The wanted velocity turned towards the one of a bounce off the body, with the mean of both speeds.
Vec3 deflected(const Vec3& velocity, const BodyContact& contact, const BallPath& path, const BallWorld& world) {
  const Vec3 off = velocity_off_body(contact, path, world);
  const float wanted_speed = length(velocity), off_speed = length(off);
  if (!(wanted_speed > 0.0f && off_speed > 0.0f)) return velocity;
  const Vec3 a{velocity.x / wanted_speed, velocity.y / wanted_speed, velocity.z / wanted_speed};
  const Vec3 b{off.x / off_speed, off.y / off_speed, off.z / off_speed};
  const float cosine = dot(a, b);
  if (!(cosine > -1.0f && cosine < 1.0f)) return velocity;
  // The original does not bring the axis to length 1, so the turn is smaller and the speed drops a little unless the two are square.
  const Vec3 axis{a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
  const float half_angle = math::crt_acos(cosine) * contact.deflection * 0.5f;
  const float s = math::crt_sin(half_angle);
  const Vec3 turned = math::rotate({axis.x * s, axis.y * s, axis.z * s, math::crt_cos(half_angle)}, a);
  return scaled(turned, (off_speed + wanted_speed) * 0.5f);
}

}  // namespace

Vec3 velocity_off_body(const BodyContact& contact, const BallPath& path, const BallWorld& world) {
  const Arrival in = arrival(contact, path, world);
  return rebound(contact.body_normal, contact.body_normal, in.ball_velocity, in.body_velocity, 0.75f, 0.45f, 1.1f, 0.0f, in.spin).velocity;
}

Vec3 spin_off_body(const Vec3& velocity, const BodyContact& contact, const BallPath& path, const BallWorld& world, float spin_kept) {
  const Arrival in = arrival(contact, path, world);
  const Vec3 change = unit(velocity) + scaled(unit(path.step(0, world.steps_per_second)), -1.0f);
  const Vec3 spin = rebound(contact.body_normal, unit(change), in.ball_velocity, in.body_velocity, 0.8f, 0.5f, 0.8f, spin_kept, in.spin).spin;
  const float revolutions = length(spin) * 0.5f / kPi;
  return revolutions > kMostSpinTransfer ? scaled(spin, kMostSpinTransfer / revolutions) : spin;
}

Rebound rebound(const Vec3& body_normal, const Vec3& contact_normal, const Vec3& ball_velocity, const Vec3& body_velocity, float slide,
                float bounce, float push, float spin_kept, const Vec3& ball_spin) {
  const Vec3 &n = body_normal, &d = contact_normal;
  const float approach = dot(body_velocity, n);  // of the body along its own surface normal
  const float pushes = approach > 0.0f ? 1.0f : 0.0f;
  Vec3 v = ball_velocity;
  if (pushes == 0.0f)
    if (const Vec3 relative = ball_velocity - body_velocity; dot(relative, d) < 0.0f) v = relative;

  const Vec3 into = scaled(d, dot(d, v));
  const Vec3 out{(v.x - into.x) * slide - into.x * bounce, (v.y - into.y) * slide - into.y * bounce, (v.z - into.z) * slide - into.z * bounce};
  const Vec3 pushed = scaled(scaled(n, approach), pushes);
  const Vec3 along = scaled(body_velocity - pushed, pushes);  // the body's speed along its surface

  const auto spin_from = [](float a) { return a / kBallRadius * 0.5f; };
  const float least = push > 1.0f ? push : 1.0f;
  Rebound r;
  r.velocity = {pushed.x * push + out.x, pushed.y * push + out.y, pushed.z * push + out.z};
  r.spin = {spin_kept * ball_spin.x + (spin_from(d.y * out.z - d.z * out.y) / least + spin_from(n.z * along.y - n.y * along.z) * push),
            spin_kept * ball_spin.y + (spin_from(d.z * out.x - d.x * out.z) / least + spin_from(n.x * along.z - n.z * along.x) * push),
            spin_kept * ball_spin.z + (spin_from(d.x * out.y - d.y * out.x) / least + spin_from(n.y * along.x - n.x * along.y) * push)};
  return r;
}

BallState launch_ball(const Vec3& from, const Vec3& velocity, const Vec3& spin, const BodyContact* contact, bool real, const BallPath& path,
                      const BallConstants& constants, const BallWorld& world) {
  const Vec3 v = contact && real && contact->deflection > 0.0f ? deflected(velocity, *contact, path, world) : velocity;
  float speed = length(v);
  Vec3 direction = unit(v);
  if (constants.speed_custom) {  // a debug aid of the tuning file
    speed = constants.debug_kick_speed * 0.2777778f;
    const float rise = constants.debug_kick_angle, heading = direction_degrees(v);
    direction = {table_sine(heading, 1.0f) * table_sine(rise + 90.0f, 1.0f), table_sine(rise, 1.0f),
                 table_sine(heading + 90.0f, 1.0f) * table_sine(rise + 90.0f, 1.0f)};
  }

  // The wanted spin, turned into the direction of the flight.
  const float heading = direction_degrees(direction), c = table_sine(heading + 90.0f, 1.0f), s = table_sine(heading, 1.0f);
  const float roll = spin.x * kTurn, side = spin.y * -1.0f * kTurn, about = spin.z * -1.0f * kTurn;
  Vec3 w{about * s + roll * c, side, about * c - s * roll};
  if (contact && contact->spin_transfer > 0.0f && (real || !contact->real_kick_only))
    w = w + contact->spin_transfer * spin_off_body(v, *contact, path, world);
  if (constants.rotation_custom) {  // a debug aid of the tuning file
    const float only_roll = constants.roll * kTurn;
    w = {only_roll * c + s * -0.0f, constants.curve * -1.0f * kTurn, c * -0.0f - s * only_roll};
  }

  BallState ball;
  ball.position = from;
  ball.velocity = scaled(direction, speed);
  ball.angular_momentum = scaled(w, kBallInertia);
  if (v.z != 0.0f || v.x != 0.0f) {
    const float angle = math::rough_atan2(v.x, v.z);
    ball.launch_direction = (angle < 0.0f ? angle + kTurn : angle) * kDegreesPerRadian;
  }
  ball.surface = path.surface;
  ball.rotation = path.point(1).rotation;
  return ball;
}

void prepare_no_spin(BallState& ball, uint32_t match_frame) {
  if (!ball.no_spin) {
    ball.no_spin_sequence = {};
    return;
  }
  // Spins in radians per second: across the flight between `across` and `across_to`, about the vertical axis between `side` and `side_to`.
  float across = 18.849556f, across_to = -37.699112f, side = 0.0f, side_to = 40.840706f;
  if (ball.no_spin_kind == 1) across = -32.67256f, across_to = -31.415928f, side = 1.8849558f, side_to = 3.7699115f;
  else if (ball.no_spin_kind == 2) across = 25.132742f, across_to = 37.699112f, side_to = 3.1415927f;

  float clock = 1.0f;
  if (match_frame != 0)
    for (clock = static_cast<float>(match_frame); clock > 1.0f;) clock /= 10.0f;
  const auto digits = [](float v, float scale) {
    const float shifted = v * scale;
    return std::fabs(shifted - static_cast<float>(static_cast<int32_t>(shifted)));
  };
  const float px = clock * ball.position.x, pz = clock * ball.position.z, vx = clock * ball.velocity.x, vz = clock * ball.velocity.z;
  struct Draw {
    float sign, side, across;
  };
  const std::array<Draw, 6> draws{{{0.0f, 0.0f, 0.0f},
                                   {digits(px, 1000.0f), digits(vx, 1000.0f), digits(pz, 10.0f)},
                                   {digits(px, 100.0f), digits(vx, 100.0f), digits(vz, 10.0f)},
                                   {digits(px, 10.0f), digits(vx, 10.0f), digits(pz, 100.0f)},
                                   {digits(pz, 1000.0f), digits(vz, 1000.0f), digits(vz, 100.0f)},
                                   {digits(pz, 100.0f), digits(vz, 100.0f), digits(pz, 1000.0f)}}};
  const Vec3 flight = unit(ball.velocity);
  for (size_t i = 0; i < draws.size(); ++i) {
    if (i == 0 && ball.no_spin_kind != 1 && ball.no_spin_kind != 2) {
      ball.no_spin_sequence[i] = {};
      continue;
    }
    const float turn = (across_to - across) * draws[i].across + across;
    const float curl = ((side_to - side) * draws[i].side + side) * (draws[i].sign > 0.5f ? 1.0f : -1.0f);
    ball.no_spin_sequence[i] = scaled({(flight.y * 0.0f - flight.z) * turn, curl, (flight.x - flight.y * 0.0f) * turn}, kBallInertia);
  }
}

}  // namespace pes::match
