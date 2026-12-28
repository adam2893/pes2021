#include "match/kick_spin.h"

#include <cmath>

#include "match/ball_launch.h"
#include "match/pitch_math.h"
#include "math/angle.h"
#include "math/crt_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;
using math::table_sine;

constexpr double kSmallestSine = 0.0001;

Vec3 at_most(const Vec3& v, float limit) {
  const float n = length(v);
  return n > limit ? scaled(v, limit / n) : v;
}
float distance(const Vec3& a, const Vec3& b) { return std::sqrt((a.z - b.z) * (a.z - b.z) + (a.x - b.x) * (a.x - b.x)); }
// limit - 1 thousandths at most.
float thousandths(MatchRandom& random, int32_t limit) { return static_cast<float>(random.below(limit)) / 1000.0f; }

// Of the wanted spin, before the ball's own movement. The side is that of the right foot.
struct Plan {
  float roll = -1.5f, side = 0;
  float about_flight = 0;
};

struct Planner {
  const Kicker& k;
  const KickSpinSetting& s;
  const Kicker& now;   // k itself while he kicks
  MatchRandom& random;
  KickMotion m;
  float curl = 0;      // 0 to 1
  float far = 0;       // 0 to 1: a hard shot or a long way
  float turned = 0;    // degrees between the run and the body, mirrored for the left foot
  bool backspin = false;

  Plan type_31();
  Plan curled(float share);
  Plan instep();
  Plan sideways(const KickType& type);
  Plan shot();
  Plan flat(const KickType& type);
  Plan outside();
  Plan by_technique(int technique, const KickType& type);
  Plan plan();
};

Plan Planner::type_31() {
  Plan p{-8.0f, 0.0f};
  if (k.action == kAirPass) p.roll = ramp_up(distance(k.position, s.speed.aim), 45.0f, 60.0f) * 1.5f - 8.0f;
  p.side = m.zone == 9 ? thousandths(random, 1001) + 1.0f : ramp_up(turned, 20.0f, 90.0f) * -2.0f;
  return p;
}

// Types 103 and 104: bent the other way.
Plan Planner::curled(float share) {
  Plan p;
  p.side = ((curl * 2.5f) * curl + 5.0f) - share * 1.25f;
  p.roll = p.side * -0.25f;
  if (now.action != kShot && static_cast<float>(s.attacks) * s.speed.aim.x > s.pitch.area_line && s.pitch.area_half_width > std::fabs(s.speed.aim.z))
    p.roll = p.roll * -1.0f;
  return p;
}

Plan Planner::instep() {
  if (s.cross && s.clip_touches == 1 && std::fabs(k.position.x) <= s.pitch.goal_line - 3.0f) {
    const Vec3 ball = s.speed.path.point(0).position, goal{static_cast<float>(s.attacks) * s.pitch.goal_line, 0.0f, ball.z};
    const float open = math::turn(math::direction_degrees(goal - ball), math::wrapped_degrees(k.facing_at_kick));
    const bool bends = open < 0.0f ? k.with_left && (s.asked_bend == 0 || s.asked_bend == 1) : !k.with_left && (s.asked_bend == 0 || s.asked_bend == 2);
    if (std::fabs(open) >= 30.0f && bends) return {-1.8000001f, (-5.0f - (curl * 3.0f) * curl) * 0.8f};
  }
  Plan p;
  p.side = (ramp_up(turned, 20.0f, 120.0f) * -2.3f - 1.5f) - thousandths(random, 500);
  p.roll = -2.9f - thousandths(random, 200);
  if (in(k.clip_request, 9, 10) && s.speed.power < 0.4f) p = {1.5f, p.side * 0.5f};
  if (s.clip_touches >= 2 && p.roll * p.roll + 0.0f > 4.0f) {
    const Vec3 v = math::unit({p.roll, p.side, 0.0f});
    p = {v.x * 2.0f, v.y * 2.0f, v.z * 2.0f};
  }
  return p;
}

// How the ball turns from its next place to the one after, in radians per second (0x140A6CFD0).
Vec3 seen_spin(const BallPath& path, float rate) {
  const Quaternion a = path.point(2).rotation, b = path.point(1).rotation;
  const Quaternion q = math::multiply(a, {-b.x, -b.y, -b.z, b.w});
  const float half_sine = table_sine(math::crt_acos(q.w > 1.0f ? 1.0f : std::fmax(-1.0f, q.w)) * 57.295776f, 1.0f);
  Vec3 axis{1.0f, 0.0f, 0.0f};
  if (static_cast<double>(std::fabs(half_sine)) > kSmallestSine) axis = {q.x / half_sine, q.y / half_sine, q.z / half_sine};
  return scaled(axis, rate * (math::crt_acos(q.w) * 2.0f));
}

Plan Planner::sideways(const KickType& type) {
  Plan p;
  p.side = table_sine(ramp_up(turned, 20.0f, 120.0f) * 90.0f, 1.0f) * -3.8f - thousandths(random, 300);
  if (type.contact_group == 0) p.roll = -0.25f;
  if (type.contact_group == 1) p = {-1.5f, p.side >= -1.0f ? -1.0f : p.side};
  if (type.contact_group == 2) p = {-2.5f, p.side >= -1.5f ? -1.5f : p.side};
  if (backspin) p.roll = p.roll + -2.0f;
  if ((k.clip == 2474 || k.clip == 2477 || k.clip == 2617) && m.zone == 15) {
    const Vec3 ball = relative_spin(seen_spin(s.speed.path, s.speed.world.steps_per_second), math::wrapped_degrees(k.facing_at_kick));
    p = {p.roll * 0.3f + ball.x * 0.7f, p.side * 0.3f + ball.y * 0.7f, ball.z * 0.7f + 0.0f};
  }
  return p;
}

// Technique 4 rolls whether the ball bends in or out.
Plan Planner::shot() {
  const float aside = ramp_up(turned, 20.0f, 40.0f);
  const bool volley = in(m.type, 65, 66);
  const auto in_chance = static_cast<int32_t>(volley ? 50.0f - aside * 10.0f : 40.0f - aside * 20.0f);
  const auto out_chance = static_cast<int32_t>(volley ? 40.0f - aside * 10.0f : 50.0f - aside * 20.0f);
  Plan p;
  if (random.chance(in_chance)) p.side = static_cast<float>(random.below(3000)) / 1000.0f - 1.0f;
  else if (random.chance(out_chance)) p.side = (static_cast<float>(random.below(1000)) * (2.0f - aside * 0.5f)) / 1000.0f + 1.0f;
  else p.side = (static_cast<float>(random.below(1000)) * (aside * -3.0f)) / 1000.0f - 1.0f;
  p.roll = -0.5f - thousandths(random, 1000);
  if (k.action == kShot) {
    p.roll = p.roll - ramp_up(s.speed.power, 0.8f, 1.0f) * 0.75f;
  } else {
    p.roll = p.roll + -1.5f;
    if (backspin) p.roll = p.roll + -1.0f;
  }
  const bool always_out = k.clip == 2327 || k.clip == 2416, always_in = k.clip == 2390 || k.clip == 2399 || k.clip == 2401 || k.clip == 2413;
  if ((always_out && p.side < 0.0f) || (always_in && p.side > 0.0f)) p.side = p.side * -1.0f;
  return p;
}

Plan Planner::flat(const KickType& type) {
  Plan p;
  p.side = ramp_up(std::fabs(turned), 10.0f, 80.0f) * -3.0f - thousandths(random, 300);
  if (turned < 0.0f) p.side = p.side * -1.0f;
  p.roll = -2.0f - thousandths(random, 200);
  if (type.contact_group == 1) p.roll = p.roll * 0.6f;
  if (type.contact_group == 0) p.roll = p.roll * 0.4f;
  if (backspin) p.roll = p.roll + -1.9f;
  return p;
}

Plan Planner::outside() {
  Plan p;
  p.side = ramp_up(std::fabs(turned), 3.0f, 20.0f) * (backspin ? -2.0f : -4.0f) - thousandths(random, 300);
  if (turned < 0.0f) p.side = p.side * -1.0f;
  p.roll = backspin ? std::fabs(p.side) * 0.5f - 4.0f : 1.5f;
  return p;
}

Plan Planner::by_technique(int technique, const KickType& type) {
  switch (technique) {
    case 0: case 1: case 5: case 6: case 8: case 10: return {-1.0f, 0.0f};
    case 2: return instep();
    case 3: case 12: return sideways(type);
    case 4: return shot();
    case 7: return flat(type);
    case 9: return outside();
    case 11: {
      const float side = ramp_up(turned, 20.0f, 120.0f) * -3.3f - thousandths(random, 300);
      return {-3.8f - thousandths(random, 200), side};
    }
    default: return {};
  }
}

Plan Planner::plan() {
  const KickType& type = kick_type(m.type);
  const int technique = k.clip == 2567 ? 9 : type.technique;
  if (m.type == 70) return {-5.0f, 2.0f};
  if (m.type == 81) return {0.0f, 0.5f};
  if (now.action == kShot && s.speed.power <= 0.55f && m.type == 28 && m.zone == 6 && m.height_step == 0 && m.swing == 1) return {-1.0f, 0.0f};
  switch (m.type) {
    case 100: case 101: {
      const float side = (-5.5f - (curl * 2.5f) * curl) + far * 1.5f;
      return {now.clip_request == 3 ? std::fabs(side) * 0.5f : -1.5f, side};
    }
    case 102: return {-1.5f, (-5.0f - (curl + curl) * curl) + far};
    case 103: case 104: return curled(far);
    case 31: return type_31();
    case 32: return {-1.2f, 2.0f};
    case 105:
      if (m.height_step == 0) break;
      {
        const float roll = (thousandths(random, 200) + 4.0f) + 1.0f;
        return {roll, thousandths(random, 600) - 0.3f};
      }
    case 106: case 107: {
      const float roll = -1.4f - thousandths(random, 200);
      return {roll, thousandths(random, 300) + ramp_up(std::fabs(turned), 10.0f, 80.0f)};
    }
    case 108: return {0.0f, -1.0f};
    case 132: case 133: {
      const float roll = thousandths(random, 1000) + 2.0f;
      return {roll, thousandths(random, 2000) - 1.0f};
    }
    default: break;
  }
  return by_technique(technique, type);
}

// What the ball's own way and spin leave of themselves in the kick.
Vec3 kept_from_ball(const Kicker& k, const KickSpinSetting& s, float heading) {
  const float cos = table_sine(heading + 90.0f, 1.0f), sin = table_sine(heading, 1.0f), rate = s.speed.world.steps_per_second;
  const Vec3 wanted{cos * 0.0f + sin, 0.0f, cos - sin * 0.0f}, way = s.speed.path.step(1, rate), before = math::unit(way);
  const Vec3 n = math::unit(wanted - before);
  // The direction that a bounce with a share of 0.4 across the surface and 0.8 along it turns into the wanted one.
  const float across = (n.x * wanted.x + n.y * 0.0f) + n.z * wanted.z;
  const auto undone = [&](float normal, float v) { return (normal * across) / 0.4f + (v - normal * across) / 0.8f; };
  const Vec3 after = math::unit({undone(n.x, wanted.x), undone(n.y, 0.0f), undone(n.z, wanted.z)});
  const Vec3 spin = rebound({}, math::unit(after - before), {rate * way.x, rate * way.y, rate * way.z}, {}, 0.8f, 0.4f, 1.0f, 0.2f,
                            kBallInverseInertia * s.speed.path.point(1).angular_momentum).spin;
  const float past = ((rate * 60.0f) * 60.0f) / 1000.0f * length(s.limb - (k.position - k.last_position));
  const bool soft_clip = k.clip == 2592 || k.clip == 2594 || k.clip == 2599;
  return at_most(relative_spin(scaled(spin, soft_clip ? 1.0f : ramp_down(past, 10.0f, 20.0f)), heading), 6.5f);
}
}  // namespace

Vec3 relative_spin(const Vec3& spin, float heading) {
  const float back = math::wrapped_degrees(-1.0f * math::wrapped_degrees(heading));
  const float cos = table_sine(back + 90.0f, 1.0f), sin = table_sine(back, 1.0f);
  constexpr float kTurn = 6.2831855f;
  return {(sin * spin.z + cos * spin.x) / kTurn, (spin.y / kTurn) * -1.0f, ((cos * spin.z - sin * spin.x) / kTurn) * -1.0f};
}

KickSpin kick_spin(const Kicker& k, const KickSpinSetting& s, MatchRandom& random) {
  const Kicker& now = s.now ? s.now->kicker : k;
  Planner planner{k, s, now, random, or_default(k.motion, k.action)};
  const KickMotion& m = planner.m;
  if (m.type < 0 || m.type > kKickTypes) return {{-1.5f, 0.0f, 0.0f}};
  if (k.clip == 2407) {
    const float angle = thousandths(random, 1000) * 360.0f;
    return {{table_sine(angle, 1.0f) - 0.5f, table_sine(angle + 90.0f, 1.0f) * 3.0f, 0.0f}};
  }
  if (k.clip == 2528) {
    const Vec3 spin = in(k.clip_request, 4, 6) ? Vec3{-2.0f, -5.0f, 0.0f} : Vec3{-1.0f, -6.0f, 0.0f};
    return {{spin.x, k.with_left ? spin.y * -1.0f : spin.y, 0.0f}};
  }

  int32_t ability = k.abilities.curl;
  if (k.abilities.left_footed != k.with_left)
    ability -= static_cast<int32_t>(ramp_down(static_cast<float>(k.abilities.weak_foot), 0.0f, 3.0f) * 21.0f + 3.0f);
  planner.curl = ramp_up(static_cast<float>(ability), 40.0f, 99.0f);
  planner.far = k.action == kShot ? ramp_up(s.speed.power, 0.4f, 0.9f) : ramp_up(distance(k.position, s.speed.aim), 20.0f, 40.0f);
  const float turned = math::turn(math::wrapped_degrees(k.run_direction), k.facing_at_kick);
  planner.turned = k.with_left ? turned * -1.0f : turned;
  planner.backspin = with_backspin(k.clip_request);
  Plan p = planner.plan();

  if (now.action == kShot && now.clip_request == 10 && m.height_step == 0)
    p.roll = ((ramp_up(s.goal_distance, 35.0f, 40.0f) * 100.0f) * (p.roll - -1.5f)) / 100.0f - 1.5f;
  if (k.with_left) p.side = p.side * -1.0f;
  const bool bend_matters = (s.cross && kick_type(m.type).contact_group == 2) || (in(k.clip_request, 3, 4) && in(m.type, 100, 104));
  if (is_open_play_kick(now.action) && bend_matters) {
    const int32_t asked = s.now ? s.now->asked_bend : s.asked_bend;
    const bool other_way = s.bend == Bend::Right ? p.side >= 0.0f : s.bend == Bend::Left ? p.side <= 0.0f : true;
    if (other_way && asked != 1 && asked != 2) p.side = p.side * 0.5f;
  }

  const Vec3 kept = kept_from_ball(k, s, math::direction_degrees(s.speed.aim - k.position));
  // The original works out the speed limits here and does not use them. They take random numbers.
  KickSpeedSetting speed = s.speed;
  if (s.now) speed.aim = s.now->aim, speed.power = s.now->power;
  const bool with_the_ball = kick_speed(now, {0.0f, 120.0f}, speed, random).with_the_ball;
  return {at_most({p.roll + kept.x, p.side + kept.y, p.about_flight + kept.z}, 8.5f), with_the_ball};
}

}  // namespace pes::match
