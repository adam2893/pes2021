#include "match/shot.h"

#include <algorithm>
#include <cmath>

#include "match/ball_launch.h"
#include "match/ball_motion.h"
#include "match/pitch_math.h"
#include "match/section_reader.h"
#include "math/angle.h"
#include "math/crt_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;
using math::table_sine;

constexpr float kGravity = 9.8f;
constexpr int32_t kShotRecord = 5;
constexpr int kNoTechnique = 13;

float level_distance(const Vec3& a, const Vec3& b) { return std::sqrt(level_squared(a, b)); }
float degrees_up(float height, float distance) { return math::crt_atan2(height, distance) * kDegrees; }
int technique_of(const Kicker& k) { return k.clip_known ? kick_type(k.motion.type).technique : kNoTechnique; }

struct Attempt {
  Vec3 aim;
  bool weak_105 = false;  // type 105 with less than nearly full power
};

// Rise in degrees of a shot with the foot.
float foot_rise(const Kicker& k, const ShotSetting& s, const Attempt& shot, uint8_t no_spin_kind, float power_share, float& speed) {
  if (s.style.low) return 4.0f;
  const KickSpeedSetting& kick = s.kick.speed;
  const ShotConstants::Kind& table = s.style.controlled ? s.tuning.controlled : s.tuning.normal;
  const float distance = level_distance(kick.path.point(0).position, shot.aim);
  float most = s.tuning.normal.rise_gauge_max;
  if (s.style.controlled) most = most + (ramp_up(distance, 15.0f, 25.0f) * 0.95f - 0.2f);
  float share = power_share;
  if (s.style.controlled && k.abilities.has(Skill::LongRangeDrive)) share = share * 0.95f;
  if (shot.weak_105 && k.motion.height_step == 0 && share <= 0.45f) share = 0.45f;
  const float rise = math::crt_pow(share, std::fmax(0.0f, table.rise_rate) + 1.0f) * (most - table.rise_gauge_min) + table.rise_gauge_min;
  const float risen = rise - (kick.path.point(1).position.y - 0.108685933f) / (rise / kGravity);
  float angle = math::crt_asin(risen / kmh_from(speed, kick.world.steps_per_second)) * kDegrees;

  const float near_and_hard = ramp_up(power_share, 0.4f, 0.8f) * ramp_down(distance, 8.0f, 15.0f);
  angle = angle * (near_and_hard * 0.5f + 1.0f);
  if (s.keeps_level_speed) speed = speed * (speed / (table_sine(angle + 90.0f, 1.0f) * speed));
  if (shot.weak_105) angle = angle + (1.0f - near_and_hard) * (k.motion.height_step != 0 ? 10.0f : 4.0f);
  const float far = (distance - 10.0f) * 0.1f;
  const float more = degrees_up((far <= 1.5f ? std::fmax(0.0f, far) : 1.5f) * power_share, distance);
  return no_spin_kind <= 1 ? angle + (1.0f - near_and_hard) * more : no_spin_kind == 2 ? angle - more * 3.0f : angle;
}

float header_rise(const ShotSetting& s, const Vec3& aim, float speed, MatchRandom& random) {
  const float power = s.command.power, rate = s.kick.speed.world.steps_per_second;
  const Vec3 ball = s.kick.speed.path.point(0).position;
  Vec3 target = aim;
  if (s.command.as_aimed && std::fabs(aim.x) > s.goal.line + 1.0f) target = {(aim.x >= 0.0f ? 1.0f : -1.0f) * s.goal.line, aim.y, 0.0f};
  const float distance = level_distance(ball, target);
  const auto frames = static_cast<float>(static_cast<int32_t>((distance + 0.5f) / (speed * 0.9f)));
  const float fall = (((kGravity / rate) / rate) * 0.5f * frames) * frames;
  const float low = degrees_up((fall - 0.3f) - ball.y, distance);
  const float share = ((static_cast<float>(random.below(100)) * 0.5f) / 100.0f + (power * 0.25f + 0.25f)) * 100.0f;
  const float high = degrees_up(((s.goal.height + 0.15f) + fall) - ball.y, distance);
  return (share * (high - low)) / 100.0f + low;
}

// Down so that the ball falls to the ground just in front of the goalkeeper.
float bouncing_rise(const Kicker& k, const ShotSetting& s, float speed) {
  const float rate = s.kick.speed.world.steps_per_second;
  const float hard = k.clip_known && technique_of(k) <= 1 ? 0.0f : ramp_up(speed, 50000.0f / (rate * 3600.0f), 80000.0f / (rate * 3600.0f));
  const float distance = std::fmax(0.1f, s.keeper_distance.value_or(s.distance_to_goal) - (hard * 100.0f * 1.5f / 100.0f + 1.5f));
  const auto frames = static_cast<float>(static_cast<int32_t>((distance + 0.5f) / speed));
  const float fall = (((kGravity / rate) / rate) * 0.5f * frames) * frames;
  return std::fmax(-45.0f, degrees_up(fall - s.kick.speed.path.point(0).position.y, distance));
}

// Metres per frame.
Vec3 shot_velocity(const Kicker& k, const ShotSetting& s, const Attempt& shot, uint8_t no_spin_kind, MatchRandom& random, bool& with_the_ball) {
  const float power = s.command.power, rate = s.kick.speed.world.steps_per_second;
  const int technique = technique_of(k);
  float speed = shot_speed(k, s, technique != 0 ? power : 1.0f, random, with_the_ball);
  if (k.action == kQuickShot) {
    const float strong = square(ramp_up(static_cast<float>(k.abilities.kicking_power), 40.0f, 90.0f));
    speed = std::fmin(speed, (((85.0f - strong) * 97.5f) / 100.0f + strong) * 1000.0f / (rate * 3600.0f));
  }
  float angle = 0;
  if (s.style.bounces_at_keeper) angle = bouncing_rise(k, s, speed);
  else if (technique == 1) angle = ramp_up(level_distance(s.kick.speed.path.point(0).position, shot.aim), 6.0f, 12.0f) * 3.0f + 3.0f;
  else if (technique == 0) angle = header_rise(s, shot.aim, speed, random);
  else angle = foot_rise(k, s, shot, no_spin_kind, ramp_up(power, 0.1f, 1.0f), speed);

  const float heading = math::wrapped_degrees(math::direction_degrees(shot.aim - s.kick.speed.path.point(1).position));
  const float level = table_sine(angle + 90.0f, 1.0f), up = table_sine(angle, 1.0f);
  return {speed * (table_sine(heading, level) + 0.0f), up * speed, speed * (table_sine(heading + 90.0f, level) + 0.0f)};
}

// Of six aims from the wanted one inwards, the one with the freest way.
Vec3 free_aim(const Kicker& k, const ShotSetting& s, Attempt shot, uint8_t no_spin_kind, MatchRandom& random, bool& with_the_ball) {
  const Vec3 wanted = shot.aim, ball = s.kick.speed.path.point(1).position;
  Vec3 best = wanted;
  float least = 100.0f;
  for (int i = 0; i < 6; ++i) {
    const float inwards = static_cast<float>(i) * 0.2f, rest = 1.0f - inwards;
    shot.aim = {wanted.x * rest + wanted.x * inwards, wanted.y * rest + wanted.y * inwards, wanted.z * rest + inwards * (wanted.z * 0.3f)};
    shot_velocity(k, s, shot, no_spin_kind, random, with_the_ball);  // not used, but it takes random numbers
    const float blocked = blocked_share(ball, shot.aim, level_distance(ball, shot.aim), s.opponents, s.kick.speed.world.steps_per_second);
    // The middle is preferred when the way is blocked, the corner when it is free.
    float corner = static_cast<float>(i) * 0.01f;
    if (blocked >= 0.5f) corner = corner * -1.0f;
    if (least > blocked - corner) least = blocked - corner, best = shot.aim;
  }
  return best;
}

// By how many degrees the spin bends the ball away from the straight line, seen where it has flown as far as the aim is.
float bend_of(const Vec3& velocity, const Vec3& spin, const Vec3& aim, const BodyContact& contact, const ShotSetting& s) {
  constexpr int kSteps = 250;
  const KickSpeedSetting& kick = s.kick.speed;
  const float rate = kick.world.steps_per_second;
  const Vec3 from = kick.path.point(0).position;
  const float distance = level_squared(from, aim);
  BallState ball = launch_ball(from, scaled(velocity, rate), spin, &contact, false, kick.path, s.ball, kick.world);
  for (int i = 0; i < kSteps; ++i) {
    step_ball(ball, s.ball, 1.0f / rate, {.update_rotation = false, .launch_step = i == 0});
    if (level_squared(from, ball.position) > distance) return math::turn(direction(from, aim), direction(from, ball.position));
  }
  return 0.0f;
}

void set_spin(KickRecord& record, const Vec3& spin) {
  record.has_roll = record.has_side_spin = true;
  record.roll = spin.x, record.side_spin = spin.y, record.spin_about_flight = spin.z;
}
}  // namespace

ShotConstants decode_shot_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  ShotConstants c;
  std::array<float, 6> advance_loop;
  std::array<float, 4> loop;  // the first is an angle that the shot does not read: it is fixed in the code
  std::array<float, 3> rise;
  in.read(advance_loop);
  const auto kind = [&](ShotConstants::Kind& k) {
    in.read(k.gauge_max), in.read(k.gauge_mid), in.read(k.gauge_min), in.read(rise);
    k.rise_gauge_max = rise[0], k.rise_gauge_min = rise[1], k.rise_rate = rise[2];
  };
  kind(c.controlled), in.read(loop), kind(c.normal);
  const auto& peak = advance_loop;
  c.chip = {.dist_max = peak[0], .dist_min = peak[1], .far_peak_full = peak[2], .far_peak_weak = peak[3], .near_peak_full = peak[4], .near_peak_weak = peak[5],
            .own_share = loop[1], .speed_full = loop[2], .speed_weak = loop[3]};
  return c;
}

float blocked_share(const Vec3& ball, const Vec3& aim, float distance, std::span<const ShotOpponent> opponents, float rate) {
  const float reach = ramp_up(distance, 5.0f, 30.0f) * 100.0f * 5.0f / 100.0f + 5.0f, wanted = math::direction_degrees(aim - ball);
  float most = 0;
  for (const ShotOpponent& o : opponents) {
    if (o.distance_squared > square(distance + 3.0f)) break;
    const float width = o.goalkeeper ? reach * 1.5f : reach;
    const int32_t frames = std::min(static_cast<int32_t>(std::sqrt(o.distance_squared) * 2.0f), o.goalkeeper ? 0 : 30);
    const auto steps = static_cast<float>(static_cast<int32_t>((rate * static_cast<float>(frames)) / 60.0f + 0.5f));
    const Vec3 place{steps * o.velocity.x + o.position.x, steps * o.velocity.y + o.position.y, steps * o.velocity.z + o.position.z};
    const float seen = math::direction_degrees(place - ball);
    const bool behind = std::fabs(math::turn(seen, math::direction_degrees(place - aim))) <= 90.0f;
    const float away = behind ? level_distance(aim, place) / width : std::fabs(math::turn(wanted, seen)) / degrees_up(width, distance);
    const float share = o.goalkeeper ? (1.0f - away) * 1.5f : 1.0f - away;
    if (share >= 0.0f) most = std::fmax(share >= 1.0f ? 1.0f : share, most);
  }
  return most;
}

// The speed for a power: a parabola through the three values of the table.
float shot_gauge(const ShotConstants& tuning, const ShotGauge& shot, const Vec3& ball, float goal_x, float power) {
  float distance = std::sqrt(square(ball.z - 0.0f) + square(ball.x - goal_x));
  if (shot.keeper_distance) {
    const float keeper = *shot.keeper_distance, share = keeper / (keeper + distance);
    distance = (1.0f - share) * distance + share * keeper;
  }
  power = std::fmax(power, ramp_up(distance, 15.0f, 30.0f) * 0.2f + 0.2f);

  const ShotConstants::Kind& table = shot.controlled ? tuning.controlled : tuning.normal;
  const int row = std::clamp(static_cast<int>(distance / 5.0f), 0, 5);
  const auto at_distance = [&](const std::array<float, 6>& v) {
    if (row == 5) return v[5];
    const auto i = static_cast<size_t>(row);
    return between(v[i], v[i + 1], (distance - static_cast<float>(row) * 5.0f) / 5.0f * 100.0f);
  };
  const float weak = at_distance(table.gauge_min), middle = at_distance(table.gauge_mid), full = at_distance(table.gauge_max);
  const float a = ((weak - middle) * -0.7f - (weak - full) * -0.35000002f) / -0.08575f;
  const float b = (weak - middle) / -0.35000002f - a * 0.85f;
  const float c = (weak - (a * 0.25f) * 0.25f) - b * 0.25f;
  const float p = power <= 0.95f ? std::fmax(0.25f, power) : 0.95f;
  const float speed = ((p * a) * p + p * b) + c;
  if (!shot.controlled || !shot.long_range_drive) return speed;
  return speed + (ramp_up(power, 0.4f, 0.6f) * 3.0f) * square(ramp_up(static_cast<float>(shot.kicking_power), 40.0f, 99.0f));
}

float shot_speed(const Kicker& k, const ShotSetting& s, float power, MatchRandom& random, bool& with_the_ball) {
  const float rate = s.kick.speed.world.steps_per_second;
  if (s.distance_rule) return per_frame(ramp_up(s.kick.goal_distance, 24.0f, 30.0f) * 30.0f + 70.0f, rate);
  const float wanted = shot_gauge(s.tuning, {s.style.controlled, s.keeper_distance, k.abilities.has(Skill::LongRangeDrive), k.abilities.kicking_power}, s.kick.speed.path.point(2).position,
                                  static_cast<float>(s.kick.attacks) * s.kick.pitch.goal_line, power);
  const KickSpeed most = kick_speed(k, {5.0f, k.action == kQuickShot ? 105.0f : 115.0f}, s.kick.speed, random);
  with_the_ball |= most.with_the_ball;
  return per_frame(wanted <= most.limits.most ? std::fmax(most.limits.least, wanted) : most.limits.most, rate);
}

KickChoice shoot(const Kicker& k, const ShotSetting& s, MatchRandom& random) {
  const float power = s.command.power, rate = s.kick.speed.world.steps_per_second;
  KickChoice out{s.command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  record.chip = s.command.chip;
  Attempt shot{record.note.aim, k.motion.type == 105 && power <= 0.91f};
  if (s.may_move_aim && !s.command.chip && !s.command.as_aimed && std::fabs(shot.aim.z) > s.goal.half_width * 0.5f && is_open_play_kick(k.action) && technique_of(k) != 0)
    shot.aim = free_aim(k, s, shot, record.no_spin_kind, random, out.with_the_ball);

  const KickSpin planned = kick_spin(k, s.kick, random);
  Vec3 spin = planned.spin;
  out.with_the_ball |= planned.with_the_ball;
  const int no_spin = s.style.like_free_kick ? 0 : shot.weak_105 && k.motion.height_step == 0 ? 1 : s.style.no_spin ? 2 : -1;
  if (no_spin >= 0) {
    record.no_spin = true, record.no_spin_kind = static_cast<uint8_t>(no_spin);
    set_piece_spin(record, s.command, true, s.set_piece);
    spin = {record.roll, record.side_spin, spin.z * 0.01f};
  }
  Vec3 velocity = shot_velocity(k, s, shot, record.no_spin_kind, random, out.with_the_ball);

  record.kind = kShotRecord;
  record.receiver = kNoPlayer;
  if (s.command.chip && !s.command.as_aimed) {
    set_spin(record, spin);
    record.method = KickMethod::FixedSpeed;
    record.fixed_speed = kmh_from(shot_speed(k, s, power, random, out.with_the_ball), rate);
    const float steep = ramp_up(shot.aim.y, 0.4f, 2.4f) * 15.0f + 10.0f;
    const RiseLimits limits = rise_limits(k, s.kick.speed.path, s.kick.speed.world);
    record.fixed_least_rise = limits.least;
    record.fixed_most_rise = steep <= limits.most ? steep : limits.most;
    record.flag_21 = false;
    return out;
  }

  const KickMotion& m = k.motion;
  const bool plain = !s.style.like_free_kick && !s.style.controlled && !shot.weak_105 && !s.style.low && !s.style.bounces_at_keeper;
  if (plain && m.type == 65 && (m.zone == 9 || m.zone == 11) && m.swing == 1) {
    const float hard = ramp_up(kmh_from(math::length(velocity), rate), 100.0f, 125.0f);
    const float chance = out.with_the_ball ? 1.0f : (hard * hard) * 0.5f;
    if (random.chance(static_cast<int32_t>(chance * 100.0f + 0.5f))) {
      velocity.y = velocity.y * 0.8f;
      spin.x = static_cast<float>(-random.below(800)) / 1000.0f - 2.0f;
    }
  }
  record.method = KickMethod::Given;
  record.given_velocity = s.style.like_free_kick ? velocity : math::turned(velocity, math::wrapped_degrees(-math::wrapped_degrees(bend_of(velocity, spin, shot.aim, record.contact, s))));
  set_spin(record, spin);
  record.flag_21 = s.command.as_aimed;
  record.note.aim = shot.aim;
  return out;
}

KickChoice chip_shot(const Kicker& k, const ShotSetting& s, MatchRandom& random) {
  const ShotConstants::Chip& t = s.tuning.chip;
  const KickSpeedSetting& kick = s.kick.speed;
  const Vec3 ball = kick.path.point(0).position;
  KickChoice out{s.command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  const Vec3 aim = record.note.aim;
  record.chip = s.command.chip;
  record.kind = kShotRecord;
  record.receiver = kNoPlayer;
  const auto peak = [&](float power) {
    const float percent = power * 100.0f, near = between(t.near_peak_weak, t.near_peak_full, percent), far = between(t.far_peak_weak, t.far_peak_full, percent);
    return between(near, far, ramp_up(level(ball, aim), t.dist_min, t.dist_max) * 100.0f);
  };

  if (s.command.chip && !s.command.as_aimed) {
    const float power = ramp_up(s.command.power, 0.2f, 1.0f);
    record.method = KickMethod::Lob;
    record.lob_peak = peak(power), record.lob_least_speed = 40.0f, record.lob_most_speed = 115.0f;
    record.has_roll = true, record.roll = power - 4.0f;
    return out;
  }

  const KickSpin planned = kick_spin(k, s.kick, random);
  out.with_the_ball |= planned.with_the_ball;
  set_spin(record, planned.spin);
  const float power = ramp_up(s.command.power, 0.1f, 1.0f);
  const float speed = per_frame((t.speed_full - t.speed_weak) * power + t.speed_weak, kick.world.steps_per_second);
  Vec3 velocity = math::turned({0.0f, 0.0f, table_sine(118.0f, 1.0f) * speed}, direction(ball, aim));
  velocity.y = table_sine(28.0f, 1.0f) * speed;
  velocity = math::turned(velocity, math::wrapped_degrees(-bend_of(velocity, planned.spin, aim, record.contact, s)));  // not wrapped twice as above: the last bit differs
  if (t.own_share < 1.0f) {
    KickRecord lob = record;
    lob.note.aim.y = s.goal.height * 0.5f;
    lob.method = KickMethod::Lob;
    lob.lob_peak = peak(power), lob.lob_least_speed = 25.0f, lob.lob_most_speed = 115.0f;
    velocity = plus(scaled(velocity, t.own_share), 1.0f - t.own_share, solve_kick(lob, {kick.path, s.ball, kick.world}).velocity);
  }
  record.method = KickMethod::Given;
  record.given_velocity = velocity;
  record.flag_21 = s.command.as_aimed;
  return out;
}

}  // namespace pes::match
