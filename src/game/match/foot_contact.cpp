#include "match/foot_contact.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/ball_motion.h"
#include "match/pitch_math.h"
#include "math/angle.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

namespace {
using math::Quaternion;
using math::ramp_up;
using math::table_sine;

constexpr float kTurn = 6.2831855f, kBallWidth = 0.21737187f;
constexpr Vec3 kAhead{0.0f, 0.0f, 1.0f};

float dot(const Vec3& a, const Vec3& b) { return (a.x * b.x + a.y * b.y) + a.z * b.z; }

// The kick as the foot's own movement: a foot that moves like this gives the wanted velocity and spin when it meets the ball in the middle.
struct Foot {
  Vec3 velocity;
  Vec3 spin_about_flight;  // radians per second; no point of contact gives this part
};
Foot foot_for(const FootStroke& s) {
  const Vec3 d = math::unit(s.velocity);
  const Vec3 w = math::rotate(math::rotation_between(kAhead, d), {s.spin.x * kTurn, (s.spin.y * -1.0f) * kTurn, (s.spin.z * -1.0f) * kTurn});
  const float about = dot(d, w);
  const Vec3 along{d.x * about, d.y * about, d.z * about}, rest = w - along;
  const Vec3 v{(((rest.z * d.y - rest.y * d.z) * kBallRadius) * 2.0f) + s.velocity.x, (((rest.x * d.z - rest.z * d.x) * kBallRadius) * 2.0f) + s.velocity.y,
               (((rest.y * d.x - rest.x * d.y) * kBallRadius) * 2.0f) + s.velocity.z};
  const float rise = math::rough_atan2(v.y, std::sqrt(v.x * v.x + v.z * v.z)) * kDegrees + s.tilt;
  const float speed = std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z) * s.power;
  const float heading = math::wrapped_degrees(math::wrapped_degrees(math::direction_degrees(v)) + s.turn);
  const float level = table_sine(rise + 90.0f, 1.0f) * speed;
  return {{table_sine(heading, 1.0f) * level, table_sine(rise, 1.0f) * speed, table_sine(heading + 90.0f, 1.0f) * level}, along};
}

// The direction from the point of contact through the middle of the ball.
Vec3 contact_direction(const Vec3& foot, const Vec3& wanted, const BallOffset& offset) {
  const Vec3 f = math::unit(foot);
  Vec3 level{f.x, 0.0f, f.z};
  if (const float n = std::sqrt((f.x * f.x + 0.0f) + f.z * f.z); n != 0.0f) level = {f.x / n, 0.0f / n, f.z / n};
  const Quaternion to_level = math::rotation_between(f, level);
  const Vec3 w = math::rotate(to_level, wanted);

  const float heading = math::direction_degrees(foot), back = math::wrapped_degrees(-1.0f * math::wrapped_degrees(heading));
  const float cos_back = table_sine(back + 90.0f, 1.0f), sin_back = table_sine(back, 1.0f);
  float side = (sin_back * w.z + w.x * cos_back) + offset.side, up = -w.y + offset.up;
  if (const float square = up * up + side * side; square > 1.0f) {
    const float n = std::sqrt(square);
    side = side / n, up = up / n;
  }
  const float depth = (1.0f - side * side) - up * up;
  if (depth < 0.0f) return wanted;
  const float ahead = std::sqrt(depth), cos = table_sine(heading + 90.0f, 1.0f), sin = table_sine(heading, 1.0f);
  return math::rotate({-to_level.x, -to_level.y, -to_level.z, to_level.w}, {sin * ahead + cos * side, -up, cos * ahead - sin * side});
}
}  // namespace

StruckBall strike(const FootStroke& s) {
  const Foot foot = foot_for(s);
  const Vec3 n = contact_direction(foot.velocity, math::unit(s.velocity), s.offset), f = math::unit(foot.velocity), &v = foot.velocity;
  const float speed = (f.y * v.y + f.x * v.x) + f.z * v.z;
  const Vec3 push{speed * f.x, speed * f.y, speed * f.z};
  const float through = dot(n, push);
  StruckBall ball{{n.x * through, n.y * through, n.z * through}, {}};

  // What does not go through the middle turns the ball.
  const Vec3 across = push - ball.velocity;
  const auto spin_from = [](float a) { return (a / kBallRadius) * 0.5f; };
  const Vec3 w{spin_from(across.y * n.z - across.z * n.y) + foot.spin_about_flight.x, spin_from(across.z * n.x - across.x * n.z) + foot.spin_about_flight.y,
               spin_from(across.x * n.y - across.y * n.x) + foot.spin_about_flight.z};
  const Vec3 r = math::rotate(math::rotation_between(n, kAhead), w);
  ball.spin = {r.x / kTurn, (r.y / kTurn) * -1.0f, (r.z / kTurn) * -1.0f};

  const auto square = [](const Vec3& a) { return (a.y * a.y + a.x * a.x) + a.z * a.z; };
  const float most = std::fmax(std::sqrt(square(s.spin)) + 1.0f, 8.0f);
  if (const float turning = square(ball.spin); turning > most * most) {  // more would be unnatural: the ball gets slower as well
    const float share = most / std::sqrt(turning);
    ball.spin = {ball.spin.x * share, ball.spin.y * share, ball.spin.z * share};
    ball.velocity = share * ball.velocity;
  }
  return ball;
}

BallOffset offset_limit(const KickMotion& m, const BallPath& path, const BallWorld& world, float pace) {
  const KickType& type = kick_type(m.type);
  const size_t swing = m.swing == 0 ? 0 : pace >= 22.0f ? 2 : 1, group = type.contact_group == 1 || type.contact_group == 2 ? type.contact_group : 0;
  int zone = in(m.zone, 0, 3) || in(m.zone, 14, 17) ? 2 : in(m.zone, 4, 5) || in(m.zone, 12, 13) ? 1 : 0;  // 0 ahead, 2 behind
  if (type.technique == 7) zone = std::min(zone + 1, 2);
  constexpr float kSide[3][3][3] = {{{0.08f, 0.1f, 0.16f}, {0.08f, 0.12f, 0.19f}, {0.08f, 0.14f, 0.22f}},
                                    {{0.08f, 0.1f, 0.18f}, {0.09f, 0.12f, 0.21f}, {0.1f, 0.14f, 0.24f}},
                                    {{0.08f, 0.1f, 0.18f}, {0.1f, 0.15f, 0.22f}, {0.12f, 0.16f, 0.26f}}};

  const float rate = world.steps_per_second, climb = rate * path.step(1, rate).y;
  const float high = ramp_up(((climb * climb) * 0.5f) / 9.80665f + path.point(1).position.y, kBallWidth, 0.43474373f);
  const float behind = group == 0 ? high * 0.05f + 0.08f : group == 1 ? high * 0.06f + 0.11f : high * 0.08f + 0.13f;
  const float up = zone == 0 ? high * 0.03f + 0.05f : zone == 1 ? high * 0.04f + 0.06f : behind;

  const Vec3 step = path.step(2, rate);
  const float fast = ramp_up(((rate * 60.0f) * 60.0f) / 1000.0f * std::sqrt(step.z * step.z + step.x * step.x), 15.0f, 45.0f) * 0.8f + 1.0f;
  const float reach = ramp_up(static_cast<float>(m.height_step), 1.0f, 4.0f) * 0.4f + 1.0f;
  return {(reach * fast) * kSide[swing][group][zone], (((reach - 1.0f) * high + 1.0f) * ((fast - 1.0f) * high + 1.0f)) * up};
}

}  // namespace pes::match
