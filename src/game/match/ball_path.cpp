#include "match/ball_path.h"

#include <algorithm>
#include <cmath>

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
constexpr float kDropHeight = 1.0f;                // a landing counts as a drop once the ball has been this high
constexpr float kSlowSpeedSquared = 48.22531f;     // (25 km/h)^2
constexpr float kHardFall = -5.555556f;            // -20 km/h
constexpr float kNextPeakHeight = 0.5f;
constexpr float kPi = 3.1415927f;

BallPoint point_of(const BallState& ball) { return {ball.position, ball.rotation, ball.angular_momentum}; }

void set_first_drop(BallPath& path, const Vec3& place, int32_t frames) {
  path.drops.position[0] = place;
  path.drops.frames[0] = frames;
  path.drop_on_pitch = place.y >= 0.0f;
}

// Sine and cosine of the blend below, by the original's short polynomials.
float blend_sine(float angle) {
  const float quarter_turns = std::nearbyint(0.636619747f * angle);  // to even, as the original CPU rounds
  const float x = (angle - quarter_turns * 1.57079625f) - 7.54979013e-08f * quarter_turns;
  const float xx = x * x;
  const int quadrant = static_cast<int>(quarter_turns) & 3;
  const float value = quadrant & 1 ? ((-0.00136022491f * xx + 0.0416566953f) * xx + -0.499999017f) * xx + 1.0f
                                   : ((-0.000195072702f * xx + 0.00833207555f) * xx + -0.166666523f) * (xx * x) + x;
  return quadrant & 2 ? -value : value;
}

// Arc cosine for 0 <= x <= 1, by the original's polynomial.
float blend_arc_cosine(float x) {
  const float xx = x * x;
  const float high = ((-0.0012624911f * x + 0.0066700899f) * x + -0.0170881264f) * x + 0.0308918804f;
  const float low = ((-0.0501743034f * x + 0.0889789909f) * x + -0.214598805f) * x + 1.57079625f;
  return (high * (xx * xx) + low) * std::sqrt(1.0f - x);
}

// Spherical blend from a (t = 0) to b (t = 1) the shorter way round.
Quaternion blend(const Quaternion& a, const Quaternion& b, float t) {
  const float dot = ((b.w * a.w + b.z * a.z) + b.y * a.y) + b.x * a.x;
  const bool turned = dot < 0.0f;
  const float cosine = turned ? 0.0f - dot : dot;
  float weight_a = 1.0f - t, weight_b = t;
  if (cosine < 0.999000013f) {
    const float angle = blend_arc_cosine(std::fabs(cosine));
    const float sine = blend_sine(angle);
    weight_a = blend_sine(angle * (1.0f - t)) / sine;
    weight_b = blend_sine(angle * t) / sine;
  }
  const auto mix = [&](float from, float to) { return weight_a * (turned ? 0.0f - from : from) + weight_b * to; };
  return {mix(a.x, b.x), mix(a.y, b.y), mix(a.z, b.z), mix(a.w, b.w)};
}

Vec3 blend(const Vec3& a, const Vec3& b, float t) {
  return {(b.x - a.x) * t + a.x, (b.y - a.y) * t + a.y, (b.z - a.z) * t + a.z};
}

// After a bounce: the top of the next flight, if the path still has one.
void find_next_peak(BallPath& path) {
  for (int i = 1; i < BallPath::kPoints - 1; ++i) {
    const Vec3& before = path.point(i - 1).position;
    if (before.y - path.point(i).position.y > 0.00000011920929f) {
      path.peak = before.y >= kNextPeakHeight ? before : Landings::kNone;
      return;
    }
  }
}
}  // namespace

void Landings::count_down() {
  for (int32_t& f : frames)
    if (f != 0) --f;
}

void predict_path(BallState& ball, BallPath& path, const BallConstants& constants, const BallWorld& world) {
  path.peak = Landings::kNone;
  path.peak_height = 0;
  path.drops = path.bounces = {};
  path.drop_on_pitch = false;
  path.slow_frames = path.frames = 0;

  const float dt = 1.0f / world.steps_per_second;
  bool been_high = ball.position.y >= kDropHeight;
  bool rising = ball.velocity.y >= 0.0f, slow = false;
  size_t drops = 0, bounces = 0;
  BallState last;
  for (int i = 0; i < BallPath::kPoints; ++i) {
    path.points[static_cast<size_t>(i)] = point_of(ball);
    if (i == BallPath::kPoints - 1) last = ball;
    const float fall = ball.velocity.y;
    step_ball(ball, constants, dt, {.launch_step = i == 0, .raised_pitch = world.raised_pitch});

    const int32_t frame = std::min(i + 1, BallPath::kPoints - 1);
    been_high |= ball.position.y >= kDropHeight;
    if (fall < 0.0f && ball.velocity.y > 0.0f) {
      if (been_high && drops < 3) {
        if (drops == 0) set_first_drop(path, ball.position, frame);
        path.drops.position[drops] = ball.position;
        path.drops.frames[drops++] = frame;
      }
      if (bounces < 3) {
        path.bounces.position[bounces] = ball.position;
        path.bounces.frames[bounces++] = frame;
      }
    }
    if (rising && ball.velocity.y < 0.0f) {
      path.peak = ball.position;
      path.peak_height = ball.position.y;
      rising = false;
    }
    if (!slow && ball.velocity.z * ball.velocity.z + ball.velocity.x * ball.velocity.x < kSlowSpeedSquared) {
      path.slow_place = ball.position;
      slow = true;
    }
  }
  ball = last;
}

void extend_path(BallState& end, BallPath& path, const BallConstants& constants, const BallWorld& world) {
  std::copy(path.points.begin() + 1, path.points.end(), path.points.begin());
  const float fall = end.velocity.y;
  step_ball(end, constants, 1.0f / world.steps_per_second, {.raised_pitch = world.raised_pitch});
  if (!path.bounced && path.bounces.position[0].y < 0.0f && fall < kHardFall && end.velocity.y > 0.0f) {
    set_first_drop(path, end.position, BallPath::kPoints);
    path.bounces.position[0] = end.position;
    path.bounces.frames[0] = BallPath::kPoints;
  }
  path.points.back() = point_of(end);
}

void advance_ball(Ball& ball, BallPath& path, const BallConstants& constants, const BallWorld& world, float step, bool controlled,
                  uint16_t holder) {
  if (path.drops.position[0].y >= 0.0f) {
    if (controlled || (path.point(0).position.y < kDropHeight && ball.now.velocity.y < 0.0f)) {
      path.drops = {};
      path.drop_on_pitch = false;
    } else if (path.bounced) {
      path.bounces = {};
    }
  }

  const float progress = step + ball.phase;
  const int from = static_cast<int>(ball.phase), to = static_cast<int>(progress);
  const float fraction = progress - static_cast<float>(to);
  BallPoint point = path.point(to);
  Vec3 way = point.position - path.point(from).position;
  if (fraction != 0.0f) {
    const BallPoint& next = path.point(to + 1);
    way = blend(way, next.position - point.position, fraction);
    point = {blend(point.position, next.position, fraction), blend(point.rotation, next.rotation, fraction),
             blend(point.angular_momentum, next.angular_momentum, fraction)};
  }
  const float fall = ball.now.velocity.y;
  ball.now.position = point.position;
  ball.now.velocity = world.steps_per_second * way;
  ball.now.angular_momentum = point.angular_momentum;
  ball.now.rotation = point.rotation;

  for (int i = from; i < to; ++i) {
    extend_path(ball.path_end, path, constants, world);
    path.drops.count_down();
    path.bounces.count_down();
  }
  ball.phase = fraction;
  const Vec3 spin = kBallInverseInertia * path.point(0).angular_momentum;
  ball.spin_rate = std::sqrt((spin.y * spin.y + spin.x * spin.x) + spin.z * spin.z) * 0.5f / kPi;

  if (!path.bounced) {
    path.bounced = (fall < 0.0f && ball.now.velocity.y > 0.0f) || ball.now.position.y == kBallRadius;
    if (path.bounced && path.peak.y >= kNextPeakHeight) find_next_peak(path);
  }
  path.holder = holder;
  if (std::sqrt(ball.now.velocity.z * ball.now.velocity.z + ball.now.velocity.x * ball.now.velocity.x) * 3.6f < 1.0f) ++path.slow_frames;
  ++path.frames;
}

}  // namespace pes::match
