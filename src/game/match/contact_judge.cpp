#include "match/contact_judge.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

#include "math/angle.h"

namespace pes::match {
namespace {

template <int32_t... kActions>
constexpr bool one_of(int32_t action) { return ((action == kActions) || ...); }
// Groups of actions, table 0x1426484F0.
constexpr bool moves(int32_t a) { return one_of<0, 2, 3>(a); }
constexpr bool kicks(int32_t a) { return one_of<8, 9, 10>(a); }
constexpr bool slides(int32_t a) { return one_of<11, 12>(a); }
constexpr bool blocks(int32_t a) { return one_of<56, 57, 58, 59, 60, 61, 69>(a); }
constexpr bool defends(int32_t a) { return slides(a) || a == 13 || blocks(a); }
constexpr bool off_feet(int32_t a) { return one_of<16, 17>(a); }  // staggers or falls
constexpr bool on_ball(int32_t a) {
  return (a >= 4 && a <= 14) || (a >= 35 && a <= 39) || (a >= 41 && a <= 43) || (a >= 56 && a <= 61) || one_of<25, 27, 28, 31, 32, 33, 50, 51, 54, 63, 64, 65, 66, 68, 69>(a);
}
constexpr bool harmless(int32_t a) {
  return (a >= 2 && a <= 7) || (a >= 20 && a <= 24) || (a >= 44 && a <= 49) || (a >= 87 && a <= 89) || one_of<0, 16, 18, 26, 30, 34, 40, 52, 53, 55, 62, 67, 70, 71, 73, 74, 91>(a);
}
constexpr int32_t kTrap = 7, kTackle = 13, kBlocks = 14, kDive = 15, kStagger = 16, kFall = 17, kWrestle = 20, kDodge = 21, kKeeperBlock = 56, kDuel = 72;

constexpr bool leg(int32_t part) { return part >= 1 && part <= 6; }
constexpr bool hand(int32_t part) { return one_of<12, 13, 16, 17>(part); }
bool tackles(const Collider& c) { return defends(c.action) || c.lunges; }                        // 0x140844510
bool slides_in(const Collider& c) { return c.reaches && slides(c.action); }                      // 0x140844C80
bool committed(const Collider& c) { return c.action == kTackle && c.frame > c.touch >> 1; }
bool stumbling(const Collider& c, float rate) {  // beats 8 to 16
  return stumbles(c.clip) && c.frame > frames_of(8, rate) && c.frame < frames_of(16, rate);
}
bool jumps(const Collider& c) { return c.jumps_from >= 0; }
float share(float v, float from, float width) { return v <= from ? 0.0f : v >= from + width ? 1.0f : (v - from) / width; }
float apart(float a, float b) { return std::fabs(math::turn(a, b)); }
float way(const Vec3& run) { return run.x == 0 && run.z == 0 ? 0.0f : math::direction_degrees(run); }
float kmh(float rate) { return ((rate * 60.0f) * 60.0f) / 1000.0f; }

float depth_of(const Collider& other, const Collision& met) {
  if (leg_of(met.own_part) != 2 && slides_in(other) && (leg_of(met.other_part) == 2 || leg_of(met.other_part) == leg_of(other.limb))) return 0.2f;
  return met.depth - 0.46f;
}

int32_t kind_of_hit(const Collider& own, const Collider& other, const Collision& met) {
  const int32_t by = leg_of(met.other_part);
  const bool with_it = by == 2 || by == leg_of(other.limb);
  if (slides(other.action) && with_it) return 2;
  if (!(committed(other) || other.lunges) || own.action == kDodge || !with_it) return 0;
  if ((other.phase == 8 || other.phase == 2) && by == 2) return 0;
  return own.action != kDuel && other.phase != 1 ? 1 : 0;
}

// He expects it: the limits rise by a quarter.
bool ready_for_it(const Collider& own, const Collider& other, int32_t hit) {
  if (off_feet(other.action) && (defends(own.action) || own.lunges)) return true;
  if (other.action == kDodge && !other.lunges) return true;
  if (own.action == kDodge) return !tackles(other) || other.let_go;
  if ((own.action == kDuel || other.action == kDuel) && hit == 0) return true;
  return kicks(own.action) && own.frame < own.touch;
}

// Clips of a standing tackle that take him along when both run the same way. 0x140A6E360
bool sweeps(int32_t clip) {
  if (clip < 0xCC5 || clip > 0xCE0) return false;
  constexpr uint32_t kSet = 1u << 0 | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 8 | 1u << 9 | 1u << 10 | 1u << 12 | 1u << 13 | 1u << 14 | 1u << 18 | 1u << 20 | 1u << 23 | 1u << 25 | 1u << 26 | 1u << 27;
  return kSet >> (clip - 0xCC5) & 1;
}

// 0x140844540. before: the result so far.
bool falls_at_once(const Collider& own, const Collider& other, const Collision& met, const ColliderPose& pose, const ContactLimits& c, int32_t before, float speed, float rate) {
  if (own.action == kFall || own.action == kDive || (own.action == kDuel && other.action == kDuel)) return false;
  const int32_t own_leg = leg_of(met.own_part), other_leg = leg_of(met.other_part);
  if (slides_in(other) && (other_leg == leg_of(other.limb) || other_leg == 2) && (pose.standing[3] > met.place.y || (leg(met.own_part) && other_leg != 2)) &&
      apart(way(other.run), direction(other.place, met.place)) < 112.5f)
    return true;
  if ((tackles(other) || other.reaches) && (leg(met.own_part) || before > 0) && c.falls_at_once && apart(own.facing, met.towards_other) > 135.0f) return true;

  const bool wrestles = own.action == kWrestle && own.duel_form == 1;
  float limit = wrestles ? 0.1f : c.bent;
  const float of_body = wrestles ? 0.2f : c.bent_body;
  if (own.in_air) limit = c.bent_in_air;
  if ((own.action == kTackle && other.frame > other.touch >> 1) || own.lunges) limit = c.bent_by_tackle;  // his own action with the other's frame, as in the original
  if (met.bent[0] > limit) return true;
  if ((!leg(met.other_part) && met.depth > 0.46f) || wrestles)
    if (met.bent[1] > of_body || met.bent[2] > of_body) return true;
  if (met.bent[3] > 0.5f) return true;
  if (before == 0) return false;

  if (off_feet(own.action)) {
    const int32_t lands = own.lands < 0 ? frames_of(4, rate) : own.lands;  // the original's answer for a clip without a jump
    const int32_t half = own.action == kFall ? lands / 2 / 2 : lands / 2;
    if (!own.in_air || own.frame >= half) return false;
    if (own.action == kStagger) {
      if (own.stagger_side == 2) return own_leg == 2 && own.brought_down_by != met.other;
      if (own_leg == 2 || own_leg == own.stagger_side) return false;
      return slides_in(other) || (other.reaches && apart(direction(other.place, other.reaches_to), met.from_other) < 45.0f);
    }
    if (own.stagger_side == 2 || own_leg != 2 || hand(met.own_part)) return false;
    return !hand(met.other_part) || blocks(other.action);
  }
  if (own_leg == 2 || harmless(other.action) || off_feet(other.action) || ((tackles(own) || own.action == kBlocks) && !own.in_air)) return false;
  if (!(apart(other.facing, met.from_other) < 60.0f) || !met.shin_3 || !met.shin_6) return false;
  return !(speed < (slides_in(other) ? 8.0f : 13.5f)) && (tackles(other) || slides_in(other));
}

// The rules that let a collision pass without a stagger, in the original's order.
bool only_brushed(const Collider& own, const Collider& other, const Collision& met, const ColliderPose& pose) {  // 0x140842950
  if (hand(met.own_part)) return true;
  if (hand(met.other_part)) return !blocks(other.action) && !own.in_air && !(met.shin_3 && met.shin_6);
  if (!leg(met.other_part) || off_feet(own.action)) return own.keeper && !blocks(own.action) && moves(own.action);
  if (!kicks(other.action) && !tackles(other) && other.action != kTrap && other.action != kDuel && !other.held && leg(met.own_part)) return true;
  if (own.speed < 13.5f) return false;
  return pose.size * -0.25f > (leg_of(met.own_part) == 1 ? pose.foot_3_ahead : pose.foot_6_ahead);
}
bool still_on_ball(const Collider& own, const Collider& other, const Collision& met) {  // 0x140842150
  if (other.action == 66 || other.action == 65) return true;
  if ((on_ball(own.action) || tackles(own)) && !on_ball(other.action) && !tackles(other)) return own.action != 4 && own.action != kTrap && own.last_touch >= 0 && own.frame <= own.last_touch && !own.let_go && !own.in_air;
  return apart(own.facing, met.towards_other) > 45.0f && own.action == kDodge && (!tackles(other) || other.let_go);
}
bool still_recovers(const Collider& own) { return own.action == kFall || (moves(own.action) && off_feet(own.action_before) && own.still_mixing); }  // 0x1408428A0
bool not_reached_yet(const Collider& own, const Collider& other, const Collision& met) {  // 0x140841AC0
  if (own.touch != 0 && own.frame < own.touch && blocks(own.action)) return true;
  if (other.touch == 0 || met.pushed) return false;
  bool early = false;
  if (!other.reaches && leg(met.own_part) && (kicks(other.action) || defends(other.action) || other.action == kBlocks) && other.touch >> 1 != 0 && leg(met.other_part)) {
    const int32_t with = leg_of(other.limb);
    early = (!tackles(other) && (with == 2 || with != leg_of(met.other_part))) || other.frame < other.touch >> 1;
  }
  if (!defends(other.action)) return early;
  const float x = other.reaches_to.x - met.place.x, z = other.reaches_to.z - met.place.z;
  if (!(z * z + x * x > 1.0f)) return early;
  return early || apart(direction(other.place, other.reaches_to), direction(other.place, met.place)) > 45.0f;
}
bool in_his_jump(const Collider& own, const Collider& other, const Collision& met, const ColliderPose& pose, float rate) {  // 0x140841DC0
  if ((!kicks(own.action) && own.action != kTrap && !blocks(own.action)) || !jumps(own)) return false;
  if ((kicks(own.action) && own.frame < own.jumps_from) || own.frame < own.touch) return true;
  if (own.frame < own.jumps_from || own.frame >= own.lands - frames_of(2, rate)) return false;
  if (leg(met.own_part) && leg(met.other_part) && leg_of(met.other_part) != leg_of(other.limb) && !met.pushed) return true;
  if (!(pose.standing[7] * 0.5f + pose.standing[8] * 0.5f > pose.head) || !(pose.standing[4] * 0.5f + pose.standing[5] * 0.5f > pose.pelvis)) return false;
  return pose.pelvis > pose.standing[4] * 0.9f + pose.standing[5] * 0.1f || own.frame < own.touch;
}
bool dodges_it(const Collider& own, const Collider& other) { return own.action == kDodge && (!tackles(other) || other.let_go); }  // 0x140841960
bool runs_away(const Collider& own, const Collider& other, const Collision& met, float rate) {  // 0x140842330
  return !on_ball(other.action) && !own.in_air && apart(way(other.run), met.from_other) > 112.5f && kmh(rate) * std::sqrt(other.run.z * other.run.z + other.run.x * other.run.x) > 13.5f;
}
bool both_only_run(const Collider& own, const Collider& other) {  // 0x1408419E0
  if (!moves(own.action)) return false;
  return moves(other.action) || (other.action != 56 && other.last_touch >= 0 && other.frame >= other.last_touch);
}
bool same_pace(const Collider& own, const Collider& other, float rate) {  // 0x1408424C0
  if (tackles(other) || kicks(other.action) || other.action == kDuel) return false;
  const Vec3 d = own.run - other.run;
  const float relative = kmh(rate) * std::sqrt(d.y * d.y + d.x * d.x + d.z * d.z);
  float more = 0;
  bool stands = false;
  if (jumps(own)) {
    if (own.frame >= own.jumps_from && own.frame < own.lands) more = -5.0f;
  } else if (kmh_from(std::sqrt(own.run.x * own.run.x + own.run.z * own.run.z), rate) < 5.0f) {
    more = 12.0f, stands = true;
  }
  if (!(more + 10.0f > relative)) return false;
  if (stands) return true;
  if (!(apart(own.facing, other.facing) < 60.0f) && !(apart(way(own.run), way(other.run)) < 60.0f)) return false;
  if (relative < 5.0f) return true;
  if (moves(own.action)) return moves(other.action);
  return moves(other.action) && own.touch != 0 && own.frame > frames_of(10, rate) + own.touch;
}

}  // namespace

ContactLimits decode_contact_limits(std::span<const uint8_t> section) {
  ContactLimits c;
  if (section.size() < 80) return c;
  const auto number = [&](size_t at) {
    float v;
    std::memcpy(&v, section.data() + at, 4);
    return v;
  };
  c.falls_at_once = section[0] != 0;
  c.rush = number(4);
  c.fall = {{{number(8), number(56)}, {number(16), number(60)}, {number(12), number(56)}}};
  c.stagger = {{{number(20), number(64)}, {number(28), number(68)}, {number(24), number(64)}}};
  c.bent_in_air = number(32), c.bent = number(36), c.bent_body = number(40), c.bent_by_tackle = number(44);
  c.fall_speed = number(48), c.stagger_speed = number(52);
  return c;
}

float closing_speed(const Collider& own, const Collider& other, float rate) {
  const auto towards = [](const Collider& a, const Collider& b) { return math::turned(a.run, math::wrapped_degrees(-1.0f * direction(a.place, b.place))).z; };
  const float own_part = towards(own, other);
  return kmh(rate) * (own_part + towards(other, own));
}

bool notices_collision(const Collider& other, const Collision& met, bool same_team) {
  if (met.pushed) {
    const Vec3& s = met.shift;
    const float room = same_team ? -0.1f : met.touched ? 0.0f : tackles(other) && (s.x * s.x + s.y * s.y) + s.z * s.z > 0.0001f ? 0.05f : 0.025f;
    const float free = 0.23f - room;
    if (met.depth > free + free) return true;
    if (other.keeper && other.action == kKeeperBlock && other.touch != 0 && other.touch - 1 < other.frame) return true;
  }
  return met.bent[0] > (met.pushed ? 0.005f : 0.2f) || met.bent[3] > 0.2f;
}

int32_t collision_result(const Collider& own, const Collider& other, const Collision& met, const ColliderPose& pose, const ContactLimits& c, float rate) {
  const bool body = leg_of(met.own_part) == 2;
  const float depth = depth_of(other, met), speed = closing_speed(own, other, rate);
  const int32_t hit = kind_of_hit(own, other, met);
  float stagger = c.stagger[hit][body], fall = c.fall[hit][body], stagger_speed = c.stagger_speed, fall_speed = c.fall_speed, rush = c.rush;
  if (one_of<56, 58, 60, 61>(other.action)) stagger = 0.1f, fall = 0.2f, stagger_speed = 7.0f, fall_speed = 15.0f;
  if (hit == 1 && sweeps(other.clip) && apart(own.facing, other.facing) < 78.75f) stagger = 0, fall = 0.05f;
  const auto scale = [&](float by) { stagger *= by, rush += rush * by, fall *= by, stagger_speed *= by, fall_speed *= by; };
  if (hit != 2 && ready_for_it(own, other, hit)) scale(1.25f);
  if (stumbling(own, rate)) scale(1.5f);
  if (other.action == kDuel && own.owns_ball && !(kicks(own.action) && own.frame <= own.touch)) {
    const float lasts = share(static_cast<float>(own.strength + 60) - static_cast<float>(other.strength), 20.0f, 80.0f) * 120.0f + 120.0f;
    if (other.duel_frames > frames_of(lasts, rate)) stagger *= 0.005f, stagger_speed = -3.0f, rush += rush * 0.5f, fall *= 0.5f, fall_speed *= 0.5f;
  }
  constexpr std::array<int32_t, 9> kResults{0, 2, 3, 1, 2, 3, 2, 3, 3};  // 0x1425EFBF0
  int32_t deep = stagger > depth ? 0 : fall > depth ? 1 : 2;
  if (body && speed > rush) deep = 2;
  int32_t result = kResults[3 * deep + (stagger_speed > speed ? 0 : fall_speed > speed ? 1 : 2)];

  if (jumps(own) && own.frame >= own.jumps_from && own.frame < own.lands && pose.foot_6 > 0.25f && pose.foot_3 > 0.25f) {
    if (own.action != kDodge && own.action != kStagger && level(own.place, other.place) < 0.65f && body) {
      const float holds = share(static_cast<float>(own.strength), 40.0f, 59.0f) * 3.0f;
      const bool before_touch = (own.last_touch >= 0 && own.frame <= own.last_touch) || own.action == kTrap || other.action == kTrap;
      result = speed > holds + (before_touch ? 25.0f : 7.0f) ? 3 : speed > (before_touch ? holds + 22.0f : holds - 6.0f) ? 2 : 0;
    }
  }
  if (kicks(own.action) && own.work == 17 && result == 0 && body && own.frame > own.touch && own.frame < frames_of(12, rate) + own.touch) result = 2;
  if (falls_at_once(own, other, met, pose, c, result, speed, rate)) return 3;

  const auto tackled_in_time = [&] {
    if (!committed(other) && !other.lunges) return false;
    return other.phase == 4 || (other.phase == 2 && other.frame > other.touch >> 1 && other.frame < frames_of(6, rate) + other.touch && !stumbling(own, rate));
  };
  const auto headed_over = [&] {
    const int32_t middle = (other.lands + other.jumps_from) / 2;
    return pose.standing[7] > pose.head && other.head > pose.standing[7] && kicks(other.action) && middle > frames_of(6, rate) && other.frame > middle - 2 && other.frame < middle + 2 && !kicks(own.action);
  };
  if (tackled_in_time() || headed_over()) result = std::max(result, 1);
  else if (apart(own.facing, other.facing) < 112.5f && own.speed > 13.5f && own.owns_ball) result = std::min(result, 2);
  if (result > 0 && (only_brushed(own, other, met, pose) || still_on_ball(own, other, met) || still_recovers(own) || not_reached_yet(own, other, met) || in_his_jump(own, other, met, pose, rate) ||
                     dodges_it(own, other) || runs_away(own, other, met, rate) || both_only_run(own, other) || same_pace(own, other, rate)))
    result = 0;
  return std::clamp(result, 0, 3);
}

// 0x140843E60.
bool staggers_from_ball(const Collider& own, const BallBlow& ball) {
  constexpr int32_t kBelly = 7, kHead = 10;
  const float way = apart(own.facing, math::direction_degrees(ball.velocity));  // 180: it comes from ahead
  if ((ball.part == 1 || ball.part == 4) && !(ball.at_hips[0] && way > 112.5f) && !(ball.at_hips[1] && way > 67.5f)) return false;  // a thigh
  float least = 55.0f;  // km/h
  if (ball.part == 12 || ball.part == 16) {  // an upper arm
    least = 75.0f;
    if (way < 45.0f || way > 135.0f) return false;
  }
  if (own.keeper || own.action == kBlocks) return false;
  if (own.action == kTrap) {
    least = 65.0f;
    if (ball.part != 0 && ball.part != kBelly && ball.part != kHead) return false;
  }
  if (ball.part == kBelly && way < 45.0f) least = std::max(70.0f, least);
  const float speed = least * 0.2777778f;
  if (speed * speed > (ball.velocity.y * ball.velocity.y + ball.velocity.x * ball.velocity.x) + ball.velocity.z * ball.velocity.z) return false;
  const bool in_his_jump = own.jumps_from > 0 && own.lands > 0 && own.jumps_from <= own.frame && own.frame <= own.lands;
  return !(kicks(own.action) && ball.ball_use == 0 && in_his_jump);  // he heads it
}

}  // namespace pes::match
