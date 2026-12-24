#include "match/set_piece.h"

#include <cmath>

#include "match/ball_launch.h"
#include "math/angle.h"
#include "math/crt_math.h"
#include "math/ramp.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;
using math::table_sine;

constexpr int32_t kPlacedKick = 3, kPlacedShot = 5;  // kinds of the kick record
constexpr float kLevelWay = 7.5f;                    // metres: the rise of a kick is given for this way over the ground

float square(float v) { return v * v; }
Vec3 scaled(const Vec3& v, float s) { return {v.x * s, v.y * s, v.z * s}; }

// By the foot's shape the ball leaves a little beside the aim: against a strong curl, else 1 or 2 degrees.
float turned(const SetPieceCommand& c, bool left_footed) {
  if (left_footed ? c.curl < -0.2f : c.curl > 0.2f) return math::wrapped_degrees(c.curl * -4.0f);
  if (left_footed) return c.curl <= 0.2f ? 1.0f : 358.0f;
  return c.curl >= -0.2f ? 359.0f : 2.0f;
}

float goal_attacked(const SetPieceSetting& s) { return s.attacks == 1 ? s.pitch.goal_line : -s.pitch.goal_line; }

// From the restart's spot to the middle of the goal.
float shot_distance(const SetPieceSetting& s) { return std::sqrt(square(s.spot.z - 0.0f) + square(s.spot.x - goal_attacked(s))); }

// How far the ball is from the front of the penalty area or from the pitch's long axis, whichever is more.
float way_to_go(const SetPieceSetting& s, const Vec3& ball) {
  return std::fmax(std::fabs(static_cast<float>(s.attacks) * s.pitch.area_line - ball.x), std::fabs(ball.z));
}

// Metres of height for kLevelWay metres of way.
float rise(const SetPieceCommand& c, bool direct, const SetPieceSetting& s, const Vec3& ball) {
  const float curl = std::fabs(c.curl);
  if (direct) {
    if (c.power <= 0.15f) return 0.3f;
    return (curl + 2.0f) * ramp_up(c.power, 0.15f, 1.0f) + (0.8f - ramp_up(shot_distance(s), 20.0f, 35.0f) * 0.2f);
  }
  if (c.low) return curl * 0.4f + (3.5f - c.lift * 0.4f);
  if (s.goal_kick) return 2.7f - c.lift * 0.6f;
  const float far = ramp_up(way_to_go(s, ball), 30.0f, 50.0f);
  return curl * 1.1f + ((far * 0.6f + 1.3f) * ramp_down(c.lift + 1.0f, 0.0f, 2.0f) + (far * 0.8f + 1.1f));
}

float direct_shot_kmh(const SetPieceCommand& c, const SetPieceSetting& s, float kicking_power) {
  const float strong = ramp_up(kicking_power, 40.0f, 95.0f);
  const float base = s.taker.number_1624 ? 110.0f : 93.0f, most = s.taker.number_1624 ? 140.0f : (strong * strong) * 20.0f + 100.0f;
  return std::fmin((ramp_up(shot_distance(s), 20.0f, 40.0f) * 20.0f + base) + c.lift * 7.0f, most);
}

float kmh(const SetPieceCommand& c, const SetPieceSetting& s, const Vec3& ball, float kicking_power) {
  const float way = way_to_go(s, ball);
  if (c.power <= 0.4f) {
    const float v = (c.lift * 4.0f + ramp_up(c.power, 0.0f, 0.4f) * 35.0f) + (ramp_up(way, 10.0f, 35.0f) * 10.0f + 45.0f);
    return c.low ? v + -5.0f : v;
  }
  const float hard = (c.power - 0.5f) + (c.power - 0.5f), strong = ramp_up(kicking_power, 40.0f, 95.0f);
  const float most = ((strong * strong) * 7.0f + (s.goal_kick ? 103.0f : 101.5f)) - ramp_down(way, 0.0f, 35.0f) * 7.0f;
  return ((most - 87.0f) * hard + 87.0f) + (c.lift * 8.0f) * ramp_down(hard, 0.0f, 1.0f);
}

// Where the kick's straight line crosses the goal line ahead, on the ground; half a second ahead when it does not.
Vec3 aimed_at(const Vec3& ball, const Vec3& velocity, const SetPieceSetting& s) {
  const float line = static_cast<float>(s.attacks) * s.pitch.goal_line, from = s.pitch.half_width, to = -s.pitch.half_width;
  const Vec3 next = velocity + ball;
  const float along = to - from, across = (next.x - ball.x) * along - (next.z - ball.z) * (line - line);
  if (std::fabs(across) >= 0.00000011920929f) {
    const float ahead = ((line - ball.x) * along - (from - ball.z) * (line - line)) / across;
    const float share = ((next.z - ball.z) * (line - ball.x) - (next.x - ball.x) * (from - ball.z)) / across;
    if (ahead >= 0.0f) return {(line - line) * share + line, 0.0f, (to - from) * share + from};
  }
  const float half = static_cast<float>(static_cast<uint32_t>(s.world.steps_per_second) >> 1);
  return {half * velocity.x + ball.x, half * velocity.y + ball.y, half * velocity.z + ball.z};
}

// The decimals of a number, taken after shifting it by one digit.
float decimals(float v) { return v * 10.0f - static_cast<float>(static_cast<int32_t>(v * 10.0f)); }

// A ball without spin still turns a little. The game reads the amount from the last digits of the ball's place and the frame number.
void small_spin(KickRecord& record, const SetPieceCommand& c, const SetPieceSetting& s, const Vec3& ball) {
  float digits = s.match_frame == 0 ? 1.0f : static_cast<float>(s.match_frame);
  while (digits > 1.0f) digits = digits / 10.0f;
  const float a = decimals(std::fabs(ball.x) * digits), b = decimals(std::fabs(ball.z) * digits) - 0.5f;
  record.roll = record.no_spin_kind == 1 ? 3.0f - c.power : record.no_spin_kind == 2 ? -1.0f - (a + a) : ((a - 0.5f) + (a - 0.5f)) * 0.1f;
  record.side_spin = (b + b) * 0.1f;
}

float most_side_spin(const SetPieceCommand& c, bool direct, const SetPieceSetting& s, const Vec3& ball, float distance, bool special) {
  if (s.goal_kick) return 1.0f;
  const float skilled = ramp_up(s.taker.curl, 40.0f, 99.0f) * 0.6f + ramp_up(s.taker.place_kicking, 40.0f, 99.0f) * 0.4f;
  const float base = (direct ? 5.0f : 4.0f) + (special ? 1.0f : skilled * skilled) * 2.5f;
  if (direct) return base - ramp_up(distance, 15.0f, 35.0f) * 2.5f;
  return (base - ramp_down(static_cast<float>(s.attacks) * ball.x, 10.0f, s.pitch.area_line) * 0.5f) - ramp_up(c.power, 0.5f, 1.0f) * 0.9f;
}

// What the lift asked for does to the error.
struct Difficulty {
  int32_t shift;        // percent: moves the chance that the ball leaves faster or slower than meant
  float size, ability;  // factor of the error; points on top of the ability
};
Difficulty difficulty(float lift) {
  if (lift > 0.9f) return {18, 1.3f, 0.0f};
  if (lift > 0.4f) return {10, 1.2f, 0.0f};
  if (lift > -0.1f) return {5, 1.15f, lift >= 0.0f ? 0.0f : -1.0f};
  if (lift < -0.9f) return {-15, 1.3f, 3.0f};
  if (lift < -0.1f) return {-5, 1.0f, 3.0f};
  return {0, 1.0f, 0.0f};
}

// Near 0 for the best takers, near 1 for poor ones.
float poorness(float ability) { return 1.0f / (math::crt_exp((ramp_down(ability, 40.0f, 99.0f) * 5.5f - 2.5f) * -1.0f) + 1.0f); }

// The largest errors: degrees up or down, degrees to a side, share of the speed, share of the spin.
struct ErrorLimits {
  float up, side, speed, spin;
};
ErrorLimits limits(SetPieceError size, float factor) {
  switch (size) {
    case SetPieceError::Cross: return {factor * 4.5f, factor * 4.0f, factor * 0.025f, factor * 0.3f};
    case SetPieceError::Shot: return {factor * 3.5f, factor * 2.5f, factor * 0.04f, factor * 0.15f};
    case SetPieceError::GoalKick: break;
  }
  return {0.0f, 2.0f, 0.02f, 0.0f};
}

float signed_share(bool positive, int32_t percent) { return static_cast<float>(positive ? percent : -percent) * 0.01f; }

void draw_error(Vec3& velocity, Vec3& spin, const SetPieceCommand& c, const SetPieceErrorSetting& s, MatchRandom& random) {
  const float outside = s.left_footed ? -1.0f : 1.0f;
  const Difficulty d = difficulty(c.lift);
  const float ability = (static_cast<float>(s.place_kicking) - (outside * spin.y <= 0.0f ? 0.0f : 5.0f)) + d.ability;
  random.below(2);  // drawn and not used
  const float poor = poorness(ability), harder = d.size - 1.0f;
  const float wanted_middle = ((poor + poor) - harder * 0.5f) - 0.2f, middle = wanted_middle <= 1.0f ? std::fmax(-0.7f, wanted_middle) : 1.0f;
  const float strength = poor / 4.2f + 0.4f;
  float low_chance = c.power > 0.65f ? 0.65f : std::fmax(0.35f, c.power);
  low_chance = low_chance <= 0.5f ? std::fmin(0.5f, harder * 0.25f + low_chance) : std::fmax(0.5f, low_chance - harder * 0.25f);

  const bool narrow_up = random.below(2) != 0;
  const auto up_roll = static_cast<float>(random.below(100));
  float up = signed_share(up_roll > low_chance * 100.0f, random.bell(narrow_up ? 1.5f : 4.0f, middle));
  up = (0.0f > up ? 0.7f : 0.8f) * up;
  const bool to_right = random.below(2) != 0;
  const float side = signed_share(to_right, random.bell(narrow_up ? 4.0f : 1.5f, middle)) * outside;
  const int32_t slow_chance = up <= 0.1f || side <= 0.1f ? 40 : 70;
  const bool fast = random.below(100) > slow_chance - d.shift;
  const float speed = signed_share(fast, random.bell(2.5f, middle)), against = speed * -1.0f;

  const ErrorLimits most = limits(s.size, d.size);
  // Up or down: the kick turned in the upright plane it flies in.
  const float tilt = math::wrapped_degrees((most.up * strength) * up);
  const float level = std::sqrt(velocity.z * velocity.z + velocity.x * velocity.x);
  const float tilt_cos = math::table_sine(tilt + 90.0f, 1.0f), tilt_sin = math::table_sine(tilt, 1.0f);
  const float ahead = tilt_cos * level + tilt_sin * velocity.y, rise = tilt_cos * velocity.y - tilt_sin * level;

  const float heading = math::wrapped_degrees((most.side * strength) * side + math::wrapped_degrees(math::direction_degrees(velocity)));
  const float cos = math::table_sine(heading + 90.0f, 1.0f), sin = math::table_sine(heading, 1.0f);
  const float faster = (most.speed * strength) * (speed * 1.5f) + 1.0f;
  velocity = {(cos * 0.0f + sin * ahead) * faster, rise * faster, (cos * ahead - sin * 0.0f) * faster};
  spin = scaled(spin, (most.spin * strength) * (0.0f > against ? against + against : against * 0.5f) + 1.0f);
}

// Does the ball go in within a metre of a post? The game looks at the ball's places behind the line, from the second one on, and measures from
// the ball's right edge for both goals.
bool enters_beside_post(const Vec3& velocity, const Vec3& spin, const SetPieceErrorSetting& s) {
  constexpr int kSteps = 250;
  const float rate = s.world.steps_per_second;
  const auto from_middle = [](const Vec3& p) { return std::fabs(p.x - kBallRadius); };
  BallState ball = launch_ball(s.path.point(1).position, scaled(velocity, rate), spin, nullptr, true, s.path, s.constants, s.world);
  const float inside = s.goal.half_width - s.goal.post_thickness * 0.5f, under = s.goal.height - s.goal.bar_thickness * 0.5f;
  for (int i = 0; i < kSteps; ++i) {
    const bool was_behind = from_middle(ball.position) >= s.goal.line;
    step_ball(ball, s.constants, 1.0f / rate, {.update_rotation = false, .launch_step = i == 0});
    const Vec3& p = ball.position;
    if (was_behind && from_middle(p) > s.goal.line && inside > std::fabs(p.z) && under > p.y && std::fabs(p.z) > inside - 1.0f) return true;
  }
  return false;
}
}  // namespace

void set_piece_spin(KickRecord& record, const SetPieceCommand& c, bool direct, const SetPieceSetting& s) {
  const Vec3 ball = s.path.point(0).position;
  record.has_roll = record.has_side_spin = true;
  if (record.no_spin) return small_spin(record, c, s, ball);

  const float distance = std::sqrt(square(ball.z - 0.0f) + square(ball.x - goal_attacked(s)));
  const bool outside = s.taker.left_footed ? c.curl > 0.0f : c.curl < 0.0f, special = s.taker.number_1624 && outside;
  const float outside_share = s.taker.outside_curler && !s.taker.number_1624 ? ramp_up(distance, 23.0f, 30.0f) * 0.2f + 0.3f : 0.25f;
  float most = most_side_spin(c, direct, s, ball, distance, special);
  if (outside && !s.taker.number_1624) most = most * outside_share;
  float size = std::fabs(c.curl);
  if (special && size > 0.3f) size = size * 0.28f + 0.55f;
  record.side_spin = ((math::direction_degrees({c.curl, 0.0f, c.forward}) - 180.0f >= 0.0f ? 1.0f : -1.0f) * most) * size;

  const float under = 0.9f - c.lift * 0.1f;
  if (s.goal_kick && s.goal_kick_backspin) {
    record.roll = under * -4.0f;
    return;
  }
  const float skilled = ramp_up(s.taker.place_kicking, 40.0f, 95.0f) * 0.7f + ramp_up(s.taker.curl, 40.0f, 95.0f) * 0.3f;
  if (c.forward > 0.0f) {
    const float roll = ((c.forward <= 0.8f ? std::fmax(0.3f, c.forward) : 0.8f) * 2.5f) * skilled + 0.1f;
    record.roll = outside ? roll * outside_share : roll;
  } else if (direct) {
    record.roll = std::fabs(record.side_spin) <= 1.5f ? c.forward * 3.0f - (1.3f - skilled) : 0.4f;
  } else {
    record.roll = under * (distance * -0.1f <= -2.0f ? std::fmax(-4.0f, distance * -0.1f) : -2.0f);
  }
}

KickRecord launch_set_piece(const SetPieceCommand& c, bool direct, const SetPieceSetting& s) {
  const Vec3 ball = s.path.point(0).position;
  const float power = s.set_kicking_power >= 0 ? static_cast<float>(s.set_kicking_power) : static_cast<float>(s.taker.kicking_power);
  const float rate = s.world.steps_per_second;

  const float heading = math::wrapped_degrees(turned(c, s.taker.left_footed) + c.direction);
  const Vec3 way{table_sine(heading, kLevelWay) + 0.0f, rise(c, direct, s, ball), table_sine(heading + 90.0f, kLevelWay) + 0.0f};
  const float speed = (direct ? direct_shot_kmh(c, s, power) : kmh(c, s, ball, power)) * 1000.0f / (rate * 3600.0f);
  Vec3 v = scaled(math::unit(way), speed);
  // The original measures the speed again and sets it once more. That can change the last bit.
  const float measured = ((rate * 60.0f) * 60.0f) / 1000.0f * std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z);
  v = scaled(math::unit(v), measured * 1000.0f / (rate * 3600.0f));

  KickRecord record = c.wish;
  record.method = KickMethod::Given;
  record.given_velocity = v;
  record.note.aim = aimed_at(ball, v, s);
  record.receiver = kNoPlayer;
  record.kind = direct ? kPlacedShot : kPlacedKick;
  if (c.no_spin && c.power < 1.0f) {
    record.no_spin = true;
    uint8_t style = s.taker.free_kick_style;
    if (s.taker.no_spin_skill) {
      // The style counts only in the attacking half, and not far out on the wing.
      if (static_cast<float>(s.attacks) * s.spot.x < 8.0f) style = 0;
      if (std::fabs(s.spot.z) > s.pitch.area_half_width + 4.0f) style = 0;
    }
    if (s.taker.dipping_skill && (!s.taker.no_spin_skill || style == 8)) record.no_spin_kind = 1;
  }
  set_piece_spin(record, c, direct, s);
  return record;
}

void add_set_piece_error(Vec3& velocity, Vec3& spin, const SetPieceCommand& c, const SetPieceErrorSetting& s, MatchRandom& random) {
  // Not taken over: the original first flies the kick without an error and does not use the result.
  const Vec3 meant = velocity, meant_spin = spin;
  draw_error(velocity, spin, c, s, random);
  if (s.size != SetPieceError::Shot || !enters_beside_post(velocity, spin, s)) return;
  const float poor = poorness(static_cast<float>(s.place_kicking));
  if ((poor * poor) * 100.0f > static_cast<float>(random.below(100))) {
    velocity = meant;
    spin = meant_spin;
    draw_error(velocity, spin, c, s, random);
  }
}

}  // namespace pes::match
