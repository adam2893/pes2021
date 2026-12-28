#include "match/ground_pass.h"

#include <algorithm>
#include <cmath>

#include "match/kick_ability.h"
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

constexpr int kNoTechnique = 13;
constexpr int32_t kPassRecord = 1;


void draw_to(PassRise& r, float near, float far, float least, float most, float percent) {
  r = {between(r.near, near, percent), between(r.far, far, percent), between(r.least_rise, least, percent), between(r.most_rise, most, percent)};
}

// How hard the ball is to keep down: 0 to 1, for a fast or awkwardly met ball on the ground.
float hard_to_control(const Kicker& k, int type, int technique, const KickSpeedSetting& s) {
  const Vec3 way = s.path.step(2, s.world.steps_per_second);
  const float kmh = kmh_from(std::sqrt(way.z * way.z + way.x * way.x), s.world.steps_per_second);
  const float skill = ramp_up(static_cast<float>(k.abilities.low_pass), 40.0f, 99.0f);
  const float mastered = (k.abilities.has(Skill::OneTouchPass) ? 2.5f : 0.0f) + (skill * 5.0f) * skill;
  const bool straight = k.clip == 2484 || k.clip == 2625 || k.clip == 2629;
  const float aside = straight ? 0.0f : std::fabs(math::turn(math::wrapped_degrees(k.run_direction), k.facing_at_kick));
  float back = ramp_up(aside, 60.0f, 100.0f);
  const float easier = (1.0f - back) * 10.0f;
  float most = easier + 40.0f, least = easier + 15.0f;
  if (in(k.clip, 2679, 2683) || in(k.clip, 2780, 2784) || technique == 9) least = 20.0f, most = 40.0f, back = 1.0f;
  else if (special_header(type) || of_reach(type) || of_stretch(type)) least = least + -5.0f, most = most + -5.0f;
  const float fast = (back * 0.5f + 0.5f) * ramp_up(kmh, least + mastered, most + mastered);
  const float awkward = std::fmax(fast, ramp_up(aside, 30.0f, 120.0f) * 0.75f);
  return ramp_down(s.path.point(0).position.y, 0.21737187f, 0.43474373f) * awkward;
}

// Where a pass of this direction and power goes without help.
}  // namespace

Vec3 gauge_point(const Vec3& from, float power, float heading, const GroundPassConstants& c) {
  Vec3 place = from;
  go(place, math::wrapped_degrees(heading), between(c.gauge_min, c.gauge_max, ramp_up(power, 0.2f, 1.0f) * 100.0f));
  return place;
}

namespace {
// Between these two the receiver can take the ball: near him, and as far as he gets while the ball is on its way.
struct Reach {
  Vec3 near, far;
};
Reach receiver_reach(const PitchPlayer& p, const Vec3& kicker, float side, float distance, float rate) {
  const PlayerMotion& m = p.motion;
  const Vec3 step = moves_with(p, 0.694444418f / rate);
  Vec3 far = p.position;
  go(far, p.facing, 0.3f);
  Vec3 near = far;
  const float metres = distance <= 35.0f ? std::fmax(5.0f, distance) : 35.0f;
  const auto flight = static_cast<int32_t>(rate * std::fmax(0.483333349f, (metres * 0.143399999f - (metres * 0.00230000005f) * metres) - 0.26820001f));

  // How far he is into a movement that turns him away.
  float turning = 0;
  if (m.in_special_action && (std::fabs(math::turn(math::direction_degrees(step), m.direction)) > 45.0f || std::fabs(math::turn(p.facing, m.direction)) > 90.0f))
    turning = ramp_up(static_cast<float>(m.frames), 0.0f, static_cast<float>(8 * static_cast<uint32_t>(rate) / 100));
  if (m.first_touch == 0.0f) turning = 0;

  bool runs_on = turning >= 1.0f || m.sprints;
  if (!runs_on && std::fabs(math::turn(p.facing, math::direction_degrees(step))) < 30.0f)
    runs_on = std::fabs(math::turn(direction(p.position, kicker), p.facing)) > ramp_down(m.kmh, 11.0f, 22.0f) * 30.0f + 30.0f;

  Vec3 way = step;
  float kmh = m.kmh, wanted = -100.0f;
  if (m.runs) {
    wanted = std::sqrt(square(p.wants_to_go.z) + square(p.wants_to_go.x));
    const float speed = wanted * 12.158f + 4.3957f;
    kmh = speed <= 25.0f ? std::fmax(0.0f, speed) : 25.0f;
    const Vec3 ahead = math::unit(way);
    const float metres_per_frame = per_frame(kmh, rate);
    way = {ahead.x * metres_per_frame, ahead.y * metres_per_frame, ahead.z * metres_per_frame};
  }
  if (!runs_on) kmh = std::fmin(kmh, 13.5f);
  else if (m.sprints) kmh = std::fmax(kmh, 16.0f);
  if (turning > 0.0f) kmh = kmh_from(std::sqrt(square(m.step_at_touch.x) + square(m.step_at_touch.z)), rate);
  float slowest = kmh > 22.0f ? (runs_on ? 16.0f : 11.0f) : kmh > 13.5f ? (runs_on ? 11.0f : 5.0f) : kmh > 8.0f && runs_on ? 5.0f : 0.0f;
  if (angle(math::direction_degrees(way), side * 90.0f) > 90.0f) slowest = std::fmin(slowest, 5.0f);

  // The frames before he reacts to the ball.
  auto before = static_cast<int32_t>(static_cast<uint32_t>(rate) / 3);
  if (turning > 0.0f) {
    before = std::max(0, static_cast<int32_t>(rate * m.first_touch + 0.5f) - static_cast<int32_t>(m.frames));
    const float half = static_cast<float>(before) * 0.5f;
    near = plus(near, half, step), far = plus(far, half, step);
    go(near, m.direction, 0.4f), go(far, m.direction, 0.7f);
  }
  if (flight < before) {
    const auto frames = static_cast<float>(flight);
    if (turning < 0.1f) far = plus(far, frames, way), near = plus(near, frames * 0.9f, way);
    return {near, far};
  }
  if (turning == 0.0f) far = plus(far, static_cast<float>(before), way), near = plus(near, static_cast<float>(before) * 0.9f, way);

  // Then he slows down on the way.
  int32_t left = flight - before;
  float heading = math::direction_degrees(way), covered = 0;
  if (turning > 0.0f) heading = math::wrapped_degrees(heading + turning * math::turn(heading, m.direction));
  for (; kmh > slowest && left > 0; --left) {
    const float metres_per_frame = per_frame(kmh, rate);
    go(far, heading, metres_per_frame);
    covered = covered + metres_per_frame;
    kmh = kmh - (runs_on ? 1.5f : 2.0f);
  }
  if (wanted > 0.0f && wanted > covered) go(far, heading, wanted - covered);
  const float last = per_frame(slowest, rate), rest = static_cast<float>(left);
  far.x = far.x + (last * table_sine(heading, 1.0f)) * rest;
  far.z = far.z + (last * table_sine(heading + 90.0f, 1.0f)) * rest;
  return {near, far};
}

// The safest of eleven points between `near`, `middle` and `far`; the middle ones are preferred.
Vec3 safest_point(const Vec3& near, const Vec3& middle, const Vec3& far, const GroundPassSetting& s, int32_t receiver, const Vec3& from, float care) {
  const auto mixed = [](const Vec3& a, const Vec3& b, float share) {
    const float rest = 1.0f - share;
    return Vec3{a.x * rest + b.x * share, a.y * rest + b.y * share, a.z * rest + b.z * share};
  };
  Vec3 best = middle;
  float least = 1.0f;
  for (int i = 0; i <= 10; ++i) {
    const Vec3 point = i <= 5 ? mixed(near, middle, static_cast<float>(i) * 0.2f) : mixed(middle, far, static_cast<float>(i - 5) * 0.2f);
    const float risk = interception_risk(s.pitch, s.kicker, receiver, point, level(from, point), from, 0.0f, s.kick.speed.world.steps_per_second) * care;
    const float safe = ramp_down(risk, 0.4f, 0.8f);
    const float weighed = risk - (1.0f - static_cast<float>(std::abs(i - 5)) / 5.0f) * ((safe * 0.25f) * safe + 0.05f);
    if (least > weighed) least = weighed, best = point;
  }
  return best;
}
}  // namespace

GroundPassConstants decode_ground_pass_constants(std::span<const uint8_t> section) {
  SectionReader in(section);
  GroundPassConstants c;
  std::array<float, 4> angle_y, receive, debug;
  std::array<float, 7> lob;
  std::array<float, 2> manual;
  std::array<float, 5> search;
  bool unused = false;
  in.read(angle_y), in.read(receive), in.read(debug), in.read_flags(c.gauge_manual_test, unused);
  in.read(lob), in.read(manual), in.read(c.manual_rate_strong), in.read(c.manual_rate_weak);
  in.read(c.manual_para_max_add), in.read(c.manual_threshold), in.read(c.para_max_speed_rate), in.read(c.para_min_speed_rate), in.read(c.assist_level);
  in.read(c.receive_speed), in.read(search);
  c.angle_for_dist_max = angle_y[0], c.angle_for_dist_min = angle_y[1], c.dist_max = angle_y[2], c.dist_min = angle_y[3];
  c.receive_add_max = receive[0], c.receive_add_min = receive[1], c.receive_dec_max = receive[2], c.receive_dec_min = receive[3];
  c.lob = {lob[0], lob[1], lob[2], lob[3], lob[4], lob[5], lob[6]};
  c.gauge_max = manual[0], c.gauge_min = manual[1];
  return c;
}

PassRise pass_rise(const Kicker& k, const KickSpinSetting& kick, bool lofted, float distance, const GroundPassConstants& c, MatchRandom& random) {
  const int type = or_default(k.motion, k.action).type;
  const int technique = k.clip_known ? kick_type(k.motion.type).technique : kNoTechnique, group = kick_type(type).contact_group;
  const float ability = kick_ability(k, kick);
  PassRise r{c.dist_min, c.dist_max, c.angle_for_dist_min, (c.angle_for_dist_max + 1.0f) - (ability * 5.0f) * ability};
  if (!is_open_play_kick(k.action)) return r;

  if ((lofted || type == 100 || type == 39) && type != 28 && type != 31 && type != 97 && type != 98) {
    float share = 0;
    if (group == 2) share = static_cast<float>(random.below(701)) / 1000.0f + 0.3f;
    else if (group == 1) share = 0.4f;
    if (share > 0.1f) draw_to(r, 8.0f, 25.0f, 7.0f, 13.0f, share * 100.0f);
  }
  const KickSpeedSetting& s = kick.speed;
  if (technique != 8) draw_to(r, 5.0f, 10.0f, 12.0f, 13.0f, hard_to_control(k, type, technique, s) * 100.0f);

  // What the movement allows. The ball's own way up or down narrows it.
  RiseLimits limits = rise_limits(k, s.path, s.world);
  const float kmh = distance * 1.42f + 32.9f, up = kmh_from(s.path.step(1, s.world.steps_per_second).y, s.world.steps_per_second);
  const float rise = between(r.least_rise, r.most_rise, ramp_up(distance, r.near, r.far) * 100.0f);
  const float kept = group == 0 || group == 3 ? 0.5f : group == 1 ? 0.25f : group == 2 ? 0.125f : 1.0f;
  const float whole = math::crt_atan2(table_sine(rise, 1.0f) * kmh + kept * up, table_sine(rise + 90.0f, 1.0f) * kmh) * kDegrees;
  if (limits.least < whole && whole < limits.most) {
    if (up > 0.0f) limits.least = whole;
    else if (up < 0.0f) limits.most = whole;
  }
  const auto within = [&](float v) { return v <= limits.most ? std::fmax(limits.least, v) : limits.most; };
  r.least_rise = within(r.least_rise), r.most_rise = within(r.most_rise);
  return r;
}

float receive_speed(const Kicker& k, const KickSpinSetting& kick, const PitchView& pitch, const PassReceiving& p, const GroundPassConstants& c) {
  const BallPath& path = kick.speed.path;
  const auto surface = static_cast<uint32_t>(path.surface);
  float kmh = surface < c.receive_speed.size() ? c.receive_speed[surface] : 0.0f;
  const float ability = kick_ability(k, kick);
  const float distance = level(p.from, p.target);

  if (on_pitch(p.receiver) && p.adjusts) {
    float slower = 1.0f, faster = 1.0f;
    if (p.assist_level == 2) {
      if (p.aimed <= p.gauge) slower = ramp_down(p.gauge - p.aimed, c.receive_dec_min, c.receive_dec_max);
      else faster = ramp_down(p.aimed - p.gauge, c.receive_add_min, c.receive_add_max);
    }
    const float risk = interception_risk(pitch, p.kicker, p.receiver, p.target, distance, p.from, ability * 0.25f + 0.25f, kick.speed.world.steps_per_second);
    const float skill = ability * 5.0f;
    const Neighbour& marker = pitch.near[static_cast<size_t>(p.receiver)][static_cast<size_t>(1 - team_of(p.kicker))][0];
    const float marked = ramp_down(on_pitch(marker.player) ? std::sqrt(marker.distance_squared) : 50.0f, distance * 0.8f, distance);
    const PitchTeam& team = pitch.teams[static_cast<size_t>(team_of(p.kicker))];
    const auto side = static_cast<float>(team.side);
    const float backwards = ramp_up(angle(side * 90.0f, math::direction_degrees(p.target - path.point(0).position)), 100.0f, 120.0f);
    const float close = ramp_down(p.aimed, 6.0f, 10.0f);
    const float less = std::fmax(std::fmax(((slower * 8.0f) * backwards) * (1.0f - marked), ((slower * 6.0f) * close) * (1.0f - risk)), (slower * 6.0f) * (1.0f - marked));
    kmh = kmh - less;

    const float forwards = ramp_up((p.target.x - k.position.x) * side, 8.0f, 18.0f);
    const float back = side * team.lines.back, middle = side * team.lines.middle, front = side * team.lines.front;
    const float advanced = ramp_up(side * p.target.x, (middle + back) * 0.5f, (front + middle) * 0.5f);
    const float z = k.position.z;
    const float inwards = std::fabs(z) <= std::fabs(p.target.z) ? 0.0f : ramp_up((z - p.target.z) * (z >= 0.0f ? 1.0f : -1.0f), 8.0f, 18.0f);
    const float attacking = (std::fmax(forwards, inwards * advanced) * ((skill + 3.0f) * faster)) * advanced;
    const float threatened = ((skill + 10.0f) * faster) * risk;
    kmh = kmh + (ability * 0.3f + 0.7f) * std::fmax(threatened * 0.7f + attacking, attacking * 0.7f + threatened);
  } else if (on_pitch(p.receiver) && p.assist_level == 1) {
    kmh = kmh - ramp_down(p.aimed, 8.0f, 12.0f) * 3.5f;
  }
  if (!p.manual) kmh = kmh * (((c.para_max_speed_rate - c.para_min_speed_rate) * (ability * 100.0f)) / 100.0f + c.para_min_speed_rate);
  return kmh;
}

KickChoice ground_pass(const Kicker& k, const GroundPassSetting& s, MatchRandom& random) {
  const KickSpeedSetting& speed = s.kick.speed;
  const GroundPassConstants& c = s.tuning;
  const float rate = speed.world.steps_per_second;
  const Vec3 ball = speed.path.point(0).position, from = speed.path.point(1).position;
  const PitchTeam& team = s.pitch.teams[static_cast<size_t>(team_of(s.kicker))];
  const auto side = static_cast<float>(team.side);
  KickChoice out{s.command.wish, k.with_the_ball};
  KickRecord& record = out.record;
  record.kind = kPassRecord;
  record.chip = s.command.chip;
  if (s.to_nearest_mate) {
    record.receiver = s.pitch.near[static_cast<size_t>(s.kicker)][static_cast<size_t>(team_of(s.kicker))][0].player;
    if (on_pitch(record.receiver)) record.note.aim = s.pitch.players[static_cast<size_t>(record.receiver)].position;
  }
  const bool known = on_pitch(record.receiver);
  Vec3 target = record.note.aim;

  // How much the game helps, and which part of the pass's length is the user's own.
  const int32_t help = help_level(s.help, s.command, record.receiver, c.assist_level);
  const bool manual = help == kNoHelp;
  const float aimed = level(ball, target), ability = kick_ability(k, s.kick);
  float gauge = aimed, helped = 1.0f;
  if (c.gauge_manual_test && s.help.by_user) {
    gauge = level(gauge_point(from, s.command.power, s.command.direction, c), ball);
    const auto& rates = gauge <= aimed ? c.manual_rate_weak : c.manual_rate_strong;
    helped = 1.0f - own_length_share(help, aimed, gauge, ability, {rates[static_cast<size_t>(help)], c.manual_para_max_add, c.manual_threshold});
  }
  const bool adjusts = !s.help.by_user || !(manual || s.set_play || helped < 0.95f);
  PassReceiving receiving{.kicker = s.kicker, .receiver = record.receiver, .from = from, .aimed = aimed, .gauge = gauge, .assist_level = static_cast<uint8_t>(help), .adjusts = true, .manual = manual};

  if (known) {
    const PitchPlayer& receiver = s.pitch.players[static_cast<size_t>(record.receiver)];
    Reach reach = receiver_reach(receiver, k.position, side, level(record.note.aim, from), rate);
    // A slow ball meets him nearer to where he is.
    float share = 1.0f, wide = 1.0f;
    if (help == 1 && gauge > aimed) {
      share = aimed / gauge;
      const float half = share - 0.5f;
      wide = half + half <= 1.0f ? std::fmax(0.0f, half + half) : 1.0f;
    }
    if (adjusts) {
      receiving.target = reach.far;
      const auto surface = static_cast<uint32_t>(speed.path.surface);
      const float usual = surface < c.receive_speed.size() ? c.receive_speed[surface] : 0.0f;
      const float half = std::fmin(usual / receive_speed(k, s.kick, s.pitch, receiving, c), 1.0f) - 0.5f;
      share = wide = half + half <= 1.0f ? std::fmax(0.0f, half + half) : 1.0f;
    }
    const Vec3 middle{(reach.far.x - reach.near.x) * share + reach.near.x, (reach.far.y - reach.near.y) * share + reach.near.y, (reach.far.z - reach.near.z) * share + reach.near.z};
    const float kmh = receiver.motion.kmh;
    const float to_side = math::turn(direction(ball, reach.near), direction(ball, middle)) < 0.0f ? -1.0f : 1.0f;
    const auto beside = [&](const Vec3& place, float degrees) { return math::turned(place - ball, math::wrapped_degrees(degrees)) + ball; };
    const Vec3 nearer = beside(reach.near, (to_side * ((ramp_down(kmh, 5.0f, 10.0f) * 8.0f) * wide)) * -1.0f);
    const Vec3 farther = beside(middle, to_side * ((ramp_down(kmh, 6.0f, 16.0f) * 8.0f) * wide));
    const float hurry = ramp_up(kmh, 5.0f, 11.0f);
    target = safest_point(nearer, middle, farther, s, record.receiver, from, (1.0f - hurry) * (ability <= 1.0f ? std::fmax(0.0f, ability) : 1.0f) + hurry);
  }

  const float line = s.kick.pitch.goal_line - 0.5f, touch_line = s.kick.pitch.half_width - 0.5f;
  if (target.x > line) target.x = line;
  else if (-line > target.x) target.x = -line;
  if (target.y > 0.434743732f) target.y = 0.434743732f;
  else if (target.y < 0.108685933f) target.y = 0.108685933f;
  if (target.z > touch_line) target.z = touch_line;
  else if (-touch_line > target.z) target.z = -touch_line;
  const float length = level(ball, target);
  Vec3 second = target;
  if (manual) {
    second = target = gauge_point(from, s.command.power, s.command.direction, c);
  } else {
    const float metres = (1.0f - helped) * gauge + length * helped;
    const Vec3 way = math::unit(target - ball);
    target = {way.x * metres + ball.x, way.y * metres + ball.y, way.z * metres + ball.z};
  }
  const float distance = level(from, target), heading = direction(from, target);

  const KickSpin planned = kick_spin(k, s.kick, random);
  out.with_the_ball |= planned.with_the_ball;
  Vec3 spin = planned.spin;
  const auto limits = [&] {
    const KickSpeed possible = kick_speed(k, {5.0f, 90.0f}, speed, random);
    out.with_the_ball |= possible.with_the_ball;
    return possible.limits;
  };
  if (s.rolls_only) {
    record.method = KickMethod::Given;
    record.given_velocity = {};
    go(record.given_velocity, math::wrapped_degrees(heading), 15000.0f / (rate * 3600.0f));
  } else if (known && s.receiver_distance_squared < 196.0f && lobs_over_opponent(s.pitch, s.kicker, k.abilities.low_pass, target, false, c.lob)) {
    const SpeedLimits possible = limits();
    record.method = KickMethod::Lob;
    record.lob_least_speed = possible.least, record.lob_most_speed = possible.most;
    record.lob_peak = between(c.lob.lob_height_dist_min, c.lob.lob_height_dist_max, ramp_up(distance, c.lob.enemy_dist_min, c.lob.enemy_dist_max) * 100.0f);
    spin.x = -5.0f - static_cast<float>(random.below(200)) / 100.0f;
    if (!manual) {
      const Vec3 way = math::unit(target - ball);
      const float metres = std::fmin(8.0f, length * 0.8f);
      target = {way.x * metres + ball.x, 0.0f, way.z * metres + ball.z};
    }
  } else {
    receiving.target = target, receiving.aimed = length, receiving.adjusts = adjusts;
    record.method = KickMethod::ArriveWithSpeed;
    record.arrival_speed = receive_speed(k, s.kick, s.pitch, receiving, c);
    const SpeedLimits possible = limits();
    record.least_start_speed = possible.least, record.most_start_speed = possible.most;

    const auto surface = static_cast<uint32_t>(speed.path.surface);
    const float usual = surface < c.receive_speed.size() ? c.receive_speed[surface] : 0.0f;
    const bool lofted = changes_sides(s.pitch, s.kicker, record.receiver, target, speed.path, rate) ||
                        crosses_from_wing(s.pitch, s.kicker, record.receiver, target, speed.path, s.kick.pitch.area_half_width, s.kick.pitch.goal_area_half_width) ||
                        (!(usual - 0.1f > record.arrival_speed) && !adjusts && gauge > length);
    const PassRise window = pass_rise(k, s.kick, lofted, distance, c, random);
    const float rise = between(window.least_rise, window.most_rise, ramp_up(distance, window.near, window.far) * 100.0f);
    // A ball met in the air may go down or up more steeply, around the way it would fall by itself.
    const float in_the_air = ramp_up(ball.y, 0.543429673f, 1.08685935f) * 100.0f;
    const auto frames = static_cast<float>(static_cast<int32_t>(distance / per_frame(distance * 1.42f + 32.9f, rate) + 0.5f));
    const float fall = ((((9.8f / rate) / rate) * 0.5f) * frames) * frames + 0.108685933f;
    const float straight = math::crt_atan2(fall - ball.y, distance) * kDegrees;
    const float low = straight - 10.0f > rise ? rise : std::fmax(rise - 20.0f, straight - 10.0f);
    const float high = straight + 10.0f > rise + 20.0f ? rise + 20.0f : std::fmax(rise, straight + 10.0f);
    record.least_rise = between(rise, low, in_the_air), record.most_rise = between(rise + 1.0f, high, in_the_air);
  }

  record.has_roll = record.has_side_spin = true;
  record.roll = (ramp_up(distance, 5.0f, 20.0f) * 0.4f + 0.6f) * spin.x, record.side_spin = spin.y, record.spin_about_flight = spin.z;
  record.note.aim = target;
  // Into the own goal mouth: 3 m short.
  if (-s.kick.pitch.goal_area_line > side * second.x && s.goal.half_width + 2.0f > std::fabs(second.z)) {
    const Vec3 way = second - from;
    const float metres = std::sqrt(way.x * way.x + way.z * way.z) - 3.0f;
    const Vec3 ahead = math::unit(way);
    second = {metres * ahead.x + from.x, metres * ahead.y + from.y, metres * ahead.z + from.z};
  }
  record.note.second = second;
  record.flag_21 = manual;
  return out;
}

}  // namespace pes::match
