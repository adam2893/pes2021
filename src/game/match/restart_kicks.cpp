#include "match/restart_kicks.h"

#include <array>
#include <cmath>

#include "match/ball_motion.h"
#include "match/passing_lanes.h"
#include "match/pitch_math.h"
#include "match/section_reader.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

namespace {
using math::ramp_up;
using math::table_sine;

constexpr int32_t kPassRecord = 1, kLoftedRecord = 3, kShotRecord = 5, kThrowInRecord = 16, kStillRecord = 17;
constexpr float kBallWidth = 0.21737187f;
}  // namespace

PenaltyConstants decode_penalty_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  PenaltyConstants c;
  std::array<float, 1> chip;
  std::array<float, 12> shoot;   // 9 and 11: the limits of an aim that moves in steps
  in.read(chip), in.read(shoot);
  c.chip_speed = chip[0];
  c.power_adds = shoot[0], c.power_to = shoot[1], c.power_from = shoot[2], c.height_adds = shoot[3], c.least_speed = shoot[4];
  c.ability_to = shoot[5], c.ability_from = shoot[6], c.ability_adds = shoot[7];
  c.aim_from_bar = shoot[8], c.aim_from_post = shoot[10];
  return c;
}

void penalty(KickRecord& record, const KickCommand& command, uint8_t kicking_power, const Vec3& ball, float goal_height, const PenaltyConstants& c, float rate) {
  const Vec3& aim = command.wish.note.aim;
  if (command.through_air()) {
    const float rise = (1.0f - table_sine(ramp_up(aim.y, 0.0f, goal_height) * 90.0f + 90.0f, 1.0f)) * 15.0f + 20.0f;
    const float up = table_sine(rise, 1.0f) + 0.0f, ahead = table_sine(rise + 90.0f, 1.0f) + 0.0f;
    const float heading = direction(ball, aim), along_z = table_sine(heading + 90.0f, 1.0f), along_x = table_sine(heading, 1.0f);
    const Vec3 way = math::unit(Vec3{along_x * ahead + along_z * 0.0f, up, along_z * ahead - along_x * 0.0f});
    record.method = KickMethod::Given;
    record.given_velocity = scaled(way, per_frame(c.chip_speed, rate));
    record.note.aim = aim;
    record.has_roll = true, record.roll = -4.0f;
  } else {
    record = command.wish;
    const float height = ramp_up(aim.y, kBallRadius, goal_height - kBallWidth);
    const float strong = ramp_up(static_cast<float>(kicking_power), 40.0f, 99.0f);
    const float speed = ((strong * c.ability_adds) * ramp_up(command.power, c.ability_from, c.ability_to) + ramp_up(command.power, c.power_from, c.power_to) * c.power_adds) + c.least_speed;
    record.method = KickMethod::FixedSpeed;
    record.fixed_speed = speed + height * c.height_adds;
    record.fixed_least_rise = 1.0f, record.fixed_most_rise = 45.0f;
    record.has_roll = true, record.roll = (-1.0f - command.power * 0.5f) - height;
  }
  record.receiver = kNoPlayer;
  record.kind = kShotRecord;
}

ThrowInConstants decode_throw_in_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  std::array<float, 3> support;
  std::array<float, 2> move, seamless;
  std::array<float, 5> search, speed;
  int32_t mode = 0;
  in.read(support), in.read(mode), in.read(move), in.read(seamless), in.read(search), in.read(speed);
  return {.dist_min = speed[1], .dist_max = speed[0], .adjust_speed = speed[2], .least_speed = speed[4], .most_speed = speed[3]};
}

KickRecord throw_in(const PitchView& pitch, int32_t thrower, const KickCommand& command, bool long_throw, const ThrowInConstants& c, float rate) {
  KickRecord record = command.wish;
  const PitchPlayer& from = pitch.players[static_cast<size_t>(thrower)];
  const Vec3 aim = record.note.aim;
  const float distance = level(from.position, aim);
  const float more = ramp_up(distance, c.dist_min, c.dist_max) * c.adjust_speed, least = more + c.least_speed, range = (more + c.most_speed) - least;
  const float strength = long_throw ? 100.0f : 80.0f;
  // Frames of the way, as hard and as gently as the player can.
  const float fast = distance / per_frame((range * strength) / 100.0f + least, rate), slow = distance / per_frame((range * 0.0f) / 100.0f + least, rate);
  float frames = ((ramp_up(distance, 12.0f, 20.0f) * strength) * (fast - slow)) / 100.0f + slow;

  if (on_pitch(record.receiver)) {
    if (command.as_aimed) record.note.second = aim;
    const PitchPlayer& receiver = pitch.players[static_cast<size_t>(record.receiver)];
    const float to_go = level(receiver.position, aim);
    if (to_go >= 2.0f) {
      const float aside = std::fabs(math::turn(math::wrapped_degrees(math::direction_degrees(from.expected_step(rate))), direction(from.position, aim)));
      if (aside > 60.0f) {
        frames = rate * 0.5f + to_go / (16000.0f / (rate * 3600.0f));
      } else {
        const Vec3 run = receiver.expected_step(rate);
        const float pace = std::sqrt(run.z * run.z + run.x * run.x), jog = 20800.0f / (rate * 3600.0f);
        frames = to_go / (pace > jog ? pace : jog) + (rate * 0.3f) * ramp_up(aside, 30.0f, 50.0f);
      }
    }
  }
  record.method = KickMethod::BounceInTime;
  record.bounces = 0, record.rising_arrival = false;
  record.bounce_frames = static_cast<int32_t>(std::fmin(slow, std::fmax(fast, frames)));
  record.has_roll = true, record.roll = ((100.0f - ramp_up(distance, 5.0f, 35.0f) * 100.0f) * 3.5f) / 100.0f - 4.0f;
  record.kind = kThrowInRecord;
  return record;
}

KickRecord kick_off(const KickCommand& command) {
  KickRecord record = command.wish;
  record.note.aim.x = record.note.aim.x * 0.5f;
  record.method = KickMethod::ArriveWithSpeed;
  record.least_start_speed = 6.0f, record.most_start_speed = 10.0f, record.least_rise = 1.0f, record.most_rise = 4.0f, record.arrival_speed = 6.0f;
  record.has_roll = true, record.roll = 1.0f;
  record.kind = kPassRecord;
  return record;
}

KickRecord keep_still(const KickCommand& command, const Vec3& ball) {
  KickRecord record = command.wish;
  record.kind = kStillRecord;
  record.method = KickMethod::Given, record.given_velocity = {};
  record.note.aim = ball;
  record.receiver = kNoPlayer;
  return record;
}

KickRecord goal_kick(const KickCommand& command, bool own_power, const SetPieceSetting& s) {
  if (own_power && command.power != 0.0f) return launch_set_piece(command, false, s);
  KickCommand aimed = command;
  // The curl brings the ball back to the aim.
  const float curl = -2.0f - math::ramp_down(command.forward, -1.0f, 1.0f) * 3.0f;
  const Vec3 way = math::turned(command.wish.note.aim - s.spot, math::wrapped_degrees(curl * command.curl));
  aimed.power = ramp_up(std::sqrt(way.z * way.z + way.x * way.x), 15.0f, 60.0f) * 0.95f + 0.05f;
  aimed.direction = math::direction_degrees(way);
  KickRecord record = launch_set_piece(aimed, false, s);
  record.kind = kLoftedRecord;
  return record;
}

KickRecord free_kick_at_height(const KickCommand& command, const SetPieceSetting& s) {
  KickRecord record = launch_set_piece(command, true, s);
  record.note.aim = command.wish.note.aim;
  const Vec3& v = record.given_velocity;
  record.fixed_speed = kmh_from(std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z), s.world.steps_per_second);
  record.method = KickMethod::FixedSpeed;
  record.fixed_least_rise = 1.0f, record.fixed_most_rise = 25.0f;
  record.receiver = kNoPlayer;
  record.kind = kShotRecord;
  return record;
}

}  // namespace pes::match
