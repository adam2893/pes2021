#include "match/through_pass.h"

#include <array>
#include <cmath>
#include <cstdlib>

#include "match/kick_ability.h"
#include "match/passing_lanes.h"
#include "match/pitch_math.h"
#include "match/section_reader.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kThroughRecord = 2, kClearanceRecord = 4;
constexpr float kLowArrival = 0.1f, kFlyingArrival = 0.400000006f;  // metres
constexpr bool with_the_outside(int type) { return in(type, 100, 104); }  // a group of kick types that bends most. Probable, by its effect

float towards(float value, float target, float step) {
  return target <= value + step ? std::fmax(value - step, target) : value + step;
}

// A good curler gives the pass the asked bend, the more the farther it goes.
void bend(Vec3& spin, const Kicker& k, const KickRecord& record, const Vec3& ball) {
  if ((record.asked_bend == 1 && spin.y < 0.0f) || (record.asked_bend == 2 && spin.y > 0.0f) || !with_the_outside(k.motion.type)) return;
  const float far = ramp_up(level(ball, record.note.aim), 15.0f, 26.0f);
  if (k.abilities.curl < 70) return;
  const float skill = ramp_up(static_cast<float>(k.abilities.curl), 70.0f, 99.0f) * 3.0f, most = skill + 6.0f, step = (skill + 3.0f) * far;
  if (record.asked_bend == 3) {
    spin.x = towards(spin.x, -most, step), spin.y = 0;
  } else if (record.asked_bend == 1 || record.asked_bend == 2) {
    spin.y = towards(spin.y, record.asked_bend == 1 ? most : -most, step), spin.x = 1.20000005f;
  }
}

void set_spin(KickRecord& record, const Vec3& spin) {
  record.has_roll = record.has_side_spin = true;
  record.roll = spin.x, record.side_spin = spin.y, record.spin_about_flight = spin.z;
}
}  // namespace

ThroughPassConstants decode_through_pass_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  ThroughPassConstants c;
  std::array<float, 3> head;
  std::array<float, 4> four;
  std::array<float, 6> speeds;
  std::array<float, 24> middle;
  std::array<float, 32> search;
  std::array<float, 13> rest;
  bool unused = false;
  const auto plain = [&in](auto& values) {
    for (float& v : values) in.read(v);
  };
  plain(head), in.read(four), plain(speeds), in.read(four), plain(middle);
  for (int i = 0; i < 4; ++i) in.read(four);
  plain(search), in.read(four), plain(rest), in.read_flags(c.sine_curve, unused);
  c.adjust_get_speed = speeds[2], c.adjust_get_speed_fly = speeds[3];
  c.angle_max = middle[6], c.base_get_speed = middle[12], c.base_get_speed_fly = middle[13], c.dist_max = middle[19], c.dist_min = middle[20];
  return c;
}

KickChoice through_pass(const Kicker& k, const ThroughPassSetting& s, MatchRandom& random) {
  const KickCommand& command = s.command;
  const KickSpeedSetting& speed = s.kick.speed;
  const float rate = speed.world.steps_per_second;
  const Vec3 ball = speed.path.point(0).position;
  KickChoice out{command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  const auto limits = [&](float least, float most) {
    const KickSpeed possible = kick_speed(k, {least, most}, speed, random);
    out.with_the_ball |= possible.with_the_ball;
    return possible.limits;
  };
  const auto planned_spin = [&] {
    const KickSpin planned = kick_spin(k, s.kick, random);
    out.with_the_ball |= planned.with_the_ball;
    return planned.spin;
  };
  Vec3 spin = planned_spin();
  record.chip = command.chip;
  record.kind = kThroughRecord;

  if (!on_pitch(record.receiver) || command.as_aimed) {
    const Vec3 target = lofted_gauge(speed.path.point(1).position, command.power, command.direction, s.lofted, 0.8f);
    record.note.aim = target;
    const float distance = level(ball, target);
    if (command.through_air()) {
      const LoftedPassConstants::Heights& h = s.lofted.usual;
      record.note.aim.y = 0.5f;
      const SpeedLimits possible = limits(5.0f, 115.0f);
      record.method = KickMethod::Lob;
      record.lob_least_speed = possible.least * 0.6f, record.lob_most_speed = possible.most * 0.98f;
      record.lob_peak = between((h.near_poor + h.near_good) * 0.5f, (h.far_poor + h.far_good) * 0.5f, ramp_up(distance, h.dist_min, h.dist_max) * 100.0f);
    } else {
      const float rise = between(s.ground.angle_for_dist_min, s.ground.angle_for_dist_max, ramp_up(distance, s.ground.dist_min, s.ground.dist_max) * 100.0f);
      const SpeedLimits first = limits(5.0f, 90.0f), possible = limits(first.least, first.most);
      record.method = KickMethod::ArriveWithSpeed;
      record.least_start_speed = possible.least, record.most_start_speed = possible.most;
      record.least_rise = rise - 1.0f, record.most_rise = rise, record.arrival_speed = 30.0f;
    }
    set_spin(record, planned_spin());
    return out;
  }

  const Vec3 aim = record.note.aim;
  record.note.second = aim;
  const float distance = level(ball, aim), ability = kick_ability(k, s.kick, false);
  record.flatness = ability;
  record.method = KickMethod::ReachInTime;
  record.final_rise = 0;
  const bool flies = command.through_air();
  if (flies) {
    record.low_loft = 0;
    record.rise = command.chip ? ((ramp_down(distance, 8.0f, 20.0f) * 100.0f) * 15.0f) / 100.0f + 25.0f : ((ramp_down(distance, 10.0f, 30.0f) * 100.0f) * 20.0f) / 100.0f + 22.0f;
  } else {
    const RiseLimits possible = rise_limits(k, speed.path, speed.world);
    float share = ramp_up(distance, s.tuning.dist_min, s.tuning.dist_max);
    if (s.tuning.sine_curve) share = math::table_sine(share * 90.0f, 1.0f);
    const float rise = share * s.tuning.angle_max;
    record.rise = rise > possible.most ? possible.most : possible.least > rise ? possible.least : rise;  // a rise of -0 stays -0
  }

  // As fast as asked, as far as the player can; the time of the flight follows from it.
  const SpeedLimits possible = limits(20.0f, 90.0f);
  const float usual = flies ? 90.0f : 85.0f, able = possible.most <= usual ? usual : (possible.most - usual) * ability + usual;
  float most = able <= possible.most ? able : possible.most;
  if (flies && most > 110.0f) most = 110.0f;
  const float kmh = record.asked_speed <= most ? std::fmax(possible.least, record.asked_speed) : most;
  record.most_speed = most;
  auto frames = static_cast<int32_t>(distance / per_frame(kmh, rate));
  const auto seconds = [rate](float v) { return static_cast<int32_t>(rate * v + 0.5f); };
  if (flies && spin.x < -6.0f) {
    // With much backspin the ball stops: less of it when the flight is far shorter than usual, and the ball comes down before the aim.
    if (distance >= 17.0f) {
      const float more = distance - 17.0f;
      const auto way = static_cast<int32_t>((((more * more) * 0.001f - more * 0.0726f) + 4.1152f) * distance);
      const auto usual_frames = static_cast<int32_t>((rate * static_cast<float>(way)) / 54.0f + 0.5f);
      if (frames < usual_frames) spin.x = ramp_up(static_cast<float>(std::abs(usual_frames - frames)), 0.0f, static_cast<float>(seconds(0.6f))) * 4.5f - 6.5f;
    }
    if (spin.x < -6.0f) {
      frames -= seconds(0.25f);
      go(record.note.aim, math::wrapped_degrees(direction(aim, ball)), 1.2f);
    }
  }
  if (frames <= 0) frames = static_cast<int32_t>(rate) / 3;

  const float power = s.by_user ? ramp_up(command.power, 0.1f, 1.0f) : 1.0f;
  if (flies) {
    record.arrival_height = kFlyingArrival;
    record.most_arrival_speed = power * s.tuning.adjust_get_speed_fly + s.tuning.base_get_speed_fly;
  } else {
    record.arrival_height = 0;
    record.most_arrival_speed = power * s.tuning.adjust_get_speed + s.tuning.base_get_speed;
    const bool lobs = lobs_over_opponent(s.pitch, s.kicker, k.abilities.low_pass, aim, true, s.ground.lob);
    if (lobs) record.arrival_height = kLowArrival;
    if (!lobs && std::fabs(spin.y) > 2.2f && kmh > 25.0f && distance >= 20.0f && with_the_outside(k.motion.type)) {
      spin.x = 1.20000005f, record.arrival_height = kLowArrival;
    } else if (record.with_backspin) {
      record.arrival_height = kLowArrival;
      if (spin.x >= -4.5f) spin.x = -4.5f;
      frames -= seconds(0.1f);
    }
  }
  record.frames = frames;
  bend(spin, k, record, ball);
  set_spin(record, spin);
  return out;
}

KickChoice clearance(const Kicker& k, const KickSpinSetting& kick, const KickCommand& command, const KickSetting& solving, MatchRandom& random) {
  KickChoice out{command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  record.method = KickMethod::Lob;
  record.lob_peak = 10.0f, record.lob_least_speed = 30.0f, record.lob_most_speed = 105.0f;
  const KickSpin planned = kick_spin(k, kick, random);
  out.with_the_ball |= planned.with_the_ball;
  record.has_roll = true, record.roll = planned.spin.x, record.spin_about_flight = planned.spin.z;
  // The way is worked out before the ball gets its side spin: a clearance swerves off the aim.
  record.given_velocity = solve_kick(record, solving).velocity;
  record.method = KickMethod::Given;
  record.has_side_spin = true, record.side_spin = planned.spin.y;
  record.kind = kClearanceRecord;
  return out;
}

KickRecord push(const Vec3& from, const KickCommand& command, float rate) {
  KickRecord record = command.wish;
  const Vec3& aim = record.note.aim;
  record.method = KickMethod::Given;
  record.given_velocity = {};
  go(record.given_velocity, math::wrapped_degrees(direction(from, aim)), 24000.0f / (rate * 3600.0f) * ramp_up(level(from, aim), 0.0f, 5.0f));
  record.flag_21 = false;
  return record;
}

}  // namespace pes::match
