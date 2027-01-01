#include "match/lofted_pass.h"

#include <cmath>

#include "match/kick_ability.h"
#include "match/passing_lanes.h"
#include "match/pitch_math.h"
#include "match/section_reader.h"
#include "math/crt_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;

constexpr int32_t kAirRecord = 3, kStaysLow = 3;  // kinds of the kick record
constexpr int32_t kOwnSideSpin = 4;
constexpr float kMostKmh = 115.0f;

// A user's pass goes ahead of the receiver: he runs on while the ball flies, for two seconds at most, but not past the line of the goal area. A
// far pass that would come down in front of the opponents' last line is moved behind it.
Vec3 ahead_of_receiver(const Kicker& k, const LoftedPassSetting& s, const Vec3& aim) {
  const PitchPlayer& receiver = s.pitch.players[static_cast<size_t>(s.command.wish.receiver)];
  const int own = team_of(s.kicker);
  const auto side = static_cast<float>(s.pitch.teams[static_cast<size_t>(own)].side);
  const float rate = s.kick.speed.world.steps_per_second, away = level(k.position, receiver.position);
  const float seconds = away / 17.0f <= 2.0f ? std::fmax(0.0f, away / 17.0f) : 2.0f;
  const auto second = static_cast<int32_t>(rate), frames = static_cast<int32_t>(static_cast<float>(second) * seconds);

  Vec3 step = receiver.expected_step(rate);
  float x = 0, z = 0;
  if (frames < second / 2) {
    z = static_cast<float>(frames) * step.z, x = static_cast<float>(frames) * step.x;
  } else {
    const auto first = static_cast<float>(second / 2), rest = static_cast<float>(frames - second / 2);
    z = first * step.z, x = first * step.x;
    if (square(step.z) + square(step.x) >= square(22000.0f / (rate * 3600.0f))) step = scaled(math::unit(step), per_frame(22.0f, rate));
    z = rest * step.z + z, x = rest * step.x + x;
  }

  Vec3 target = aim;
  if (side * x > 0.0f) {
    const float line = s.kick.pitch.goal_area_line;
    if (side * receiver.position.x > line) {
      x = z = 0;
    } else if (line <= side * (x + receiver.position.x) && std::fabs(x) >= 0.1f) {
      const float share = (line - side * receiver.position.x) / (side * x);
      x = x * share, z = z * share;
    }
    target = {x + receiver.position.x, aim.y, z + receiver.position.z};
  }

  Vec3 early{x * 0.3f + receiver.position.x, aim.y, z * 0.3f + receiver.position.z};
  const float behind = side * (early.x - s.pitch.teams[static_cast<size_t>(1 - own)].lines.back), room = s.command.high() ? 10.0f : 5.0f;
  if (room > behind) {
    const float far = ramp_up(away, 20.0f, 35.0f), close = ramp_up(behind, -8.0f, -3.0f), central = ramp_down(std::fabs(early.z), 10.0f, 20.0f);
    const float forward = ramp_down(angle(90.0f * side, direction(s.kick.speed.path.point(0).position, early)), 60.0f, 80.0f);
    const float before_area = ramp_down(side * early.x, s.kick.pitch.area_line - 10.0f, s.kick.pitch.area_line + 5.0f);
    const float share = (((close * far) * central) * forward) * before_area;
    early.x = (side * room + early.x) * share + (1.0f - share) * early.x;
  }
  return side * early.x <= side * target.x ? target : early;
}

// A player with the skill sends a far pass on a low way when nobody stands in it.
bool stays_low(const Kicker& k, const LoftedPassSetting& s, const Vec3& target) {
  const BallPath& path = s.kick.speed.path;
  const int own = team_of(s.kicker);
  const int32_t receiver = s.command.wish.receiver;
  if (!k.abilities.has(Skill::LowLoftedPass) || level_squared(path.point(0).position, target) <= 1024.0f || s.set_play || s.command.high()) return false;
  const Vec3 from = path.point(1).position;
  const auto side = static_cast<float>(s.pitch.teams[static_cast<size_t>(own)].side);
  if (angle(90.0f * side, direction(from, s.command.wish.note.aim)) <= 10.0f || !on_pitch(receiver) || s.to_goalkeeper) return false;
  if (on_pitch(opponent_near_way(s.pitch, s.kicker, target, 10.0f, path, s.kick.speed.world.steps_per_second))) return false;
  const float way = direction(from, target);
  for (const Neighbour& mate : s.pitch.near[static_cast<size_t>(s.kicker)][static_cast<size_t>(own)]) {
    if (!on_pitch(mate.player)) continue;
    if (mate.distance_squared > 100.0f) break;
    if (std::fabs(math::turn(way, math::wrapped_degrees(s.pitch.bearing[static_cast<size_t>(s.kicker)][static_cast<size_t>(mate.player)]))) <= 10.0f) return false;
  }
  return true;
}

void set_spin(KickRecord& record, const Vec3& spin) {
  record.has_roll = record.has_side_spin = true;
  record.roll = spin.x, record.side_spin = spin.y, record.spin_about_flight = spin.z;
}
}  // namespace

LoftedPassConstants decode_lofted_pass_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  LoftedPassConstants c;
  std::array<float, 4> attack_side, defence_side;
  std::array<float, 12> h;
  std::array<float, 3> manual;
  bool unused = false;
  in.read(attack_side), in.read(defence_side), in.read_flags(c.gauge_manual_test, unused), in.read(h), in.read(manual);
  in.read(c.manual_rate_max), in.read(c.manual_rate_strong), in.read(c.manual_rate_weak);
  in.read(c.manual_para_max_add), in.read(c.manual_threshold), in.read(c.assist_level);
  c.usual = {.dist_min = h[2], .dist_max = h[0], .near_good = h[8], .near_poor = h[9], .far_good = h[4], .far_poor = h[5]};
  c.far_by_skill = h[6], c.near_by_skill = h[10];
  c.high = {.dist_min = h[3], .dist_max = h[1], .near = h[11], .far = h[7]};
  c.gauge_max = manual[0], c.gauge_min = manual[1], c.gauge_curve = manual[2];
  return c;
}

Vec3 lofted_gauge(const Vec3& from, float power, float heading, const LoftedPassConstants& c, float factor) {
  Vec3 place = from;
  const float share = math::crt_pow(ramp_up(power, 0.2f, 1.0f), c.gauge_curve + 1.0f);
  go(place, math::wrapped_degrees(heading), between(c.gauge_min, c.gauge_max, share * 100.0f) * factor);
  return place;
}

KickChoice lofted_pass(const Kicker& k, const LoftedPassSetting& s, MatchRandom& random) {
  const KickCommand& command = s.command;
  const LoftedPassConstants& c = s.tuning;
  const Vec3 ball = s.kick.speed.path.point(0).position, from = s.kick.speed.path.point(1).position;
  KickChoice out{command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  record.chip = command.chip;
  Vec3 target = record.note.aim;
  if (s.help.by_user && on_pitch(record.receiver)) target = ahead_of_receiver(k, s, target);
  const Vec3 meeting = target;
  const bool low = stays_low(k, s, target);
  if (low) record.shot_kind = kStaysLow;

  // How long the pass gets: to the receiver, or as long as the user's own power makes it.
  const int32_t help = help_level(s.help, command, record.receiver, c.assist_level);
  const Vec3 own = lofted_gauge(from, command.as_aimed ? std::fmax(s.least_power, command.power) : command.power, command.direction, c);
  const float gauge = level(own, ball), aimed = level(ball, target), ability = kick_ability(k, s.kick);
  const auto& rates = help <= 2 && command.power >= 0.95f ? c.manual_rate_max : gauge <= aimed ? c.manual_rate_weak : c.manual_rate_strong;
  const float helped = 1.0f - own_length_share(help, aimed, gauge, ability, {rates[static_cast<size_t>(help)], c.manual_para_max_add, c.manual_threshold});
  float metres = (1.0f - helped) * gauge + helped * aimed;
  if (low) metres = std::fmin(metres, (ramp_up(gauge - aimed, -5.0f, 5.0f) * 0.1f + 0.8f) * aimed);
  target = help == kNoHelp ? own : scaled(math::unit(target - ball), metres) + ball;

  const float length = level(ball, target);
  float peak = 0, least_height = 0.3f;
  if (s.set_play) {
    peak = ((ramp_up(length, 10.0f, 50.0f) * 100.0f) * 7.0f) / 100.0f + 1.0f;
  } else if (command.high()) {
    peak = between(c.high.near, c.high.far, ramp_up(length, c.high.dist_min, c.high.dist_max) * 100.0f);
    least_height = 0.8f;
  } else {
    const float skill = (ability <= 1.0f ? std::fmax(0.0f, ability) : 1.0f) * 100.0f;
    const float near = low ? c.near_by_skill : between(c.usual.near_poor, c.usual.near_good, skill);
    const float far = low ? c.far_by_skill : between(c.usual.far_poor, c.usual.far_good, skill);
    peak = between(near, far, ramp_up(length, c.usual.dist_min, c.usual.dist_max) * 100.0f);
  }
  if (target.y < least_height) target.y = least_height;

  const KickSpeed possible = kick_speed(k, {5.0f, kMostKmh}, s.kick.speed, random);
  out.with_the_ball |= possible.with_the_ball;
  record.method = KickMethod::Lob;
  record.lob_peak = peak;
  record.lob_least_speed = possible.limits.least * 0.6f;
  record.lob_most_speed = command.high() ? possible.limits.most : possible.limits.most * 0.98f;
  if (target.y >= peak * 0.9f) target.y = peak * 0.9f;
  record.note.aim = target;
  record.note.second = low ? meeting : target;
  record.kind = kAirRecord;
  record.flag_21 = command.as_aimed;

  if (s.set_play) {
    if (std::sqrt(square(command.curl) + square(command.forward)) > 0.0f) {
      set_piece_spin(record, command, false, s.set_piece);
      return out;
    }
    record.has_roll = true, record.roll = -3.0f;
    return out;
  }
  const KickSpin planned = kick_spin(k, s.kick, random);
  out.with_the_ball |= planned.with_the_ball;
  Vec3 spin = planned.spin;
  if (low) spin.x = ((spin.x - 6.0f) - static_cast<float>(random.below(100)) / 100.0f) * 0.5f;
  set_spin(record, spin);
  return out;
}

CrossConstants decode_cross_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  std::array<float, 4> adjust, search_rate;
  CrossConstants c;
  float grounder = 0;
  for (float& v : adjust) in.read(v);
  in.read(search_rate), in.read(c.adjust_speed), in.read(grounder), in.read(c.adjust_speed_high);
  c.more_rise = adjust[0], c.more_rise_high = adjust[1];
  return c;
}

void ask_for_cross(KickCommand& command, const CrossAsked& from, const CrossConstants& c) {
  constexpr float kMps = 0.277777791f;  // of 1 km/h
  KickRecord& wish = command.wish;
  Vec3& aim = wish.note.aim;
  const float metres = level(from.ball, aim), rate = from.steps_per_second;
  float least, rise;
  if (command.loft != 0) {
    least = ramp_up(metres, 15.0f, 35.0f) * (command.high() ? 25.0f : 50.0f) + 45.0f;
    rise = (ramp_down(metres, 15.0f, 55.0f) * 3.0f + (command.high() ? 23.0f : 12.3000002f)) + (command.high() ? c.more_rise_high : c.more_rise);
    if (command.high()) least = least + c.adjust_speed_high;
  } else {
    least = ramp_up(metres, 8.0f, 27.0f) * 22.0f + 70.0f;
    rise = ramp_up(metres, 12.0f, 40.0f) * 2.20000005f + 1.70000005f;
  }
  const float per_frame = (least * 1000.0f) / (rate * 3600.0f), kmh = ((rate * 60.0f) * 60.0f) / 1000.0f * per_frame;
  wish.shot_least_speed = kmh * kMps;
  wish.shot_most_speed = std::fmin(108.0f, ramp_up(metres, 7.0f, 15.0f) * 22.0f + (kmh + 8.0f)) * kMps;
  wish.shot_rise = rise, wish.low_cross = false;

  // placeholder (PH-15): the original weighs up who else could reach a usual cross (0x14097FA30, 0x14097BF80). Here nobody disturbs the receiver: near
  // enough he heads it, further away he has the time to take it down.
  const float tall = from.receiver_height > 0.0f ? from.receiver_height : 1.79999995f;
  if (command.loft == 0) aim.y = 0.375f;
  else if (command.loft == 1) aim.y = from.receiver_height > 0.0f ? tall * 0.5f : 0.75f;
  else if (command.high()) aim.y = tall + 0.400000006f;
  else if (from.receiver_height <= 0.0f) aim.y = tall;
  else aim.y = metres * metres < 400.0f ? tall - 0.200000003f : tall / 5.0f;
  wish.note.second = aim;

  // He faces it, runs straight at the side of the goal and crosses square or back: the kick's own side spin stays.
  const float way = direction(from.ball, aim);
  if (angle(from.facing, way) <= 20.0f && angle(from.ball.z > 0.0f ? 180.0f : 0.0f, from.facing) <= 35.0f && angle(from.attack_way, way) >= 88.0f)
    wish.asked_bend = kOwnSideSpin;
}

KickChoice cross(const Kicker& k, const Vec3& place, const KickSpinSetting& kick, const KickCommand& command, const CrossConstants& c, MatchRandom& random) {
  constexpr float kMps = 0.277777791f;  // of 1 km/h
  KickChoice out{command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  Vec3 target = record.note.aim;
  record.flag_21 = command.as_aimed, record.chip = command.chip;
  if (record.low_cross) record.shot_kind = kStaysLow;
  const KickSpin planned = kick_spin(k, kick, random);
  out.with_the_ball |= planned.with_the_ball;
  record.has_roll = true, record.roll = record.low_cross ? 1.70000005f : planned.spin.x;
  if (record.asked_bend != kOwnSideSpin) record.has_side_spin = true, record.side_spin = planned.spin.y;
  record.spin_about_flight = planned.spin.z;

  float distance = level(place, target);
  if (distance > 56.0f || distance < 12.0f) {
    distance = distance > 56.0f ? 56.0f : 12.0f;
    const float heading = direction(place, target), height = target.y;
    target = place;
    go(target, heading, distance);
    target.y = height;
  }
  // The original works the limits out twice; the first time only the draws count.
  out.with_the_ball |= kick_speed(k, {0.0f, 0.0f}, kick.speed, random).with_the_ball;
  const float ability = kick_ability(k, kick, false);
  record.flatness = ability;
  const float wanted_most = record.shot_most_speed * 3.5999999f, wanted_least = record.shot_least_speed * 3.5999999f;
  const KickSpeed possible = kick_speed(k, {5.0f, 90.0f}, kick.speed, random);
  out.with_the_ball |= possible.with_the_ball;
  const auto most_kmh = [&](float usual) {
    const float most = possible.limits.most, able = most <= usual ? usual : (most - usual) * ability + usual;
    return able <= most ? able : most;
  };
  if (command.loft != 0) {
    record.method = KickMethod::ShotAtHeight;
    const float most = std::fmin(most_kmh(90.0f), wanted_most);
    record.shot_most_speed = most * kMps;
    record.shot_least_speed = std::fmin(most, std::fmax(possible.limits.least, wanted_least)) * kMps;
    const float arrival = (ramp_up(distance, 15.0f, 40.0f) * 8.0f + (command.high() ? 50.0f : 65.0f)) * kMps;
    record.shot_arrival_speed = std::fmax(10.0f, (command.high() ? c.adjust_speed_high : c.adjust_speed) * kMps + arrival);
    if (record.shot_rise < 0.0f) record.shot_rise = 0;
    record.shot_least_rise = record.shot_rise - 5.0f;
    record.shot_height = std::fmin(2.55999994f, target.y + 0.1f);
    record.low_cross = false;
  } else {
    record.method = KickMethod::FixedSpeed;
    const float most = most_kmh(85.0f);
    record.fixed_speed = wanted_least <= most ? std::fmax(possible.limits.least, wanted_least) : most;
    record.low_loft = 1;
    record.fixed_least_rise = ramp_up(distance, 12.0f, 40.0f) * 2.20000005f + 1.70000005f;
    record.fixed_most_rise = record.fixed_least_rise + 2.20000005f;
  }
  record.note.aim = target;
  record.kind = kAirRecord;
  return out;
}

}  // namespace pes::match
