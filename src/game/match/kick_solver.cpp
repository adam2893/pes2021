#include "match/kick_solver.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

#include "match/pitch_math.h"
#include "math/angle.h"
#include "math/crt_math.h"
#include "math/ramp.h"

// The original has no fused multiply-add. Operation order follows it throughout: regrouping a sum changes the last bit.
#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::table_sine;

constexpr float kRadiansPerDegree = 0.017453292f, kGravity = 9.80665f, kKmhPerMps = 3.6f;

// Over the pitch, squared.
float distance2(const Vec3& a, const Vec3& b) { return square(a.z - b.z) + square(a.x - b.x); }
// The original's length of a vector, the vertical part first.
float speed_of(const Vec3& v) { return std::sqrt((v.y * v.y + v.x * v.x) + v.z * v.z); }
float heading_to(const Vec3& from, const Vec3& to) { return math::direction_degrees(to - from); }

// The state of a try, stepped ahead.
class Flight {
 public:
  Flight(const KickRecord& record, const KickSetting& setting, const Vec3& spin)
      : record_(record), setting_(setting), spin_(spin), rate_(setting.world.steps_per_second), simplified_((square(spin.y) + square(spin.x)) + square(spin.z) <= 0.0f) {}

  void simplify(bool on) { simplified_ = on; }
  // velocity in metres per second
  void launch(const Vec3& from, const Vec3& velocity) {
    ball_ = launch_ball(from, velocity, spin_, &record_.contact, false, setting_.path, setting_.constants, setting_.world);
    launched_ = true;
  }
  void step(float seconds) {
    step_ball(ball_, setting_.constants, seconds, {simplified_, false, launched_, setting_.world.raised_pitch});
    launched_ = false;
  }
  void step() { step(1.0f / rate_); }
  const Vec3& position() const { return ball_.position; }
  const Vec3& velocity() const { return ball_.velocity; }

 private:
  const KickRecord& record_;
  const KickSetting& setting_;
  const Vec3& spin_;
  float rate_;
  bool simplified_, launched_ = false;
  BallState ball_;
};

class Solver {
 public:
  Solver(const KickRecord& record, const KickSetting& setting, const Vec3& spin)
      : r_(record), s_(setting), spin_(spin), rate_(setting.world.steps_per_second), from_(setting.path.point(1).position), flight_(record, setting, spin) {}

  Vec3 reach_in_time();
  Vec3 pass_along_ground();
  Vec3 lofted_pass();
  Vec3 bounce_in_time();
  Vec3 arrive_with_speed();
  Vec3 fixed_speed();
  Vec3 shot_at_height();
  Vec3 lob();
  Vec3 drop_at_time();

 private:
  float per_frame(float kmh) const { return (kmh * 1000.0f) / (rate_ * 3600.0f); }
  float target_height() const { return r_.note.aim.y <= kBallRadius ? kBallRadius : r_.note.aim.y; }
  void launch(const Vec3& per_frame) { flight_.launch(from_, {rate_ * per_frame.x, rate_ * per_frame.y, rate_ * per_frame.z}); }
  float flown2() const { return distance2(from_, flight_.position()); }
  static Vec3 along(float heading) { return {table_sine(heading, 1.0f), 0.0f, table_sine(heading + 90.0f, 1.0f)}; }
  // A velocity from heading, rise and speed. The two forms round differently.
  static Vec3 aimed(float heading, float rise, float speed) {
    const Vec3 d = math::unit(along(heading));
    const float flat = table_sine(rise + 90.0f, 1.0f);
    return {speed * (flat * d.x), table_sine(rise, 1.0f) * speed, speed * (flat * d.z)};
  }
  Vec3 aimed_kmh(float heading, float rise, float kmh_thousand) const {
    const float flat = table_sine(rise + 90.0f, 1.0f), speed = kmh_thousand / (rate_ * 3600.0f);
    return {speed * (table_sine(heading, 1.0f) * flat), speed * table_sine(rise, 1.0f), speed * (table_sine(heading + 90.0f, 1.0f) * flat)};
  }
  // Turns the velocity by the angle by which the try missed: a ball with side spin curves away.
  Vec3 turned_back(const Vec3& v, float heading) const {
    float miss = heading - heading_to(from_, flight_.position());
    if (std::fabs(miss) > 180.0f) miss = miss - (miss >= 0.0f ? 1.0f : -1.0f) * 360.0f;
    miss = math::wrapped_degrees(miss);
    const float c = table_sine(miss + 90.0f, 1.0f), s = table_sine(miss, 1.0f);
    return {s * v.z + c * v.x, v.y, c * v.z - s * v.x};
  }
  Vec3 throw_velocity(const Vec3& target) const;
  Vec3 bounce_free();
  float bounce_time(float rise, float start, float end, int bounces, float kept, int arrival) const;

  const KickRecord& r_;
  const KickSetting& s_;
  const Vec3& spin_;
  float rate_;
  Vec3 from_;
  Flight flight_;
};

Vec3 Solver::reach_in_time() {
  const float rise = r_.rise <= 87.0f ? math::wrapped_degrees(std::fmax(-87.0f, r_.rise)) : 87.0f;
  const int frames = r_.frames == 0 ? 1 : r_.frames;
  const float wanted2 = distance2(from_, r_.note.aim), wanted = std::sqrt(wanted2);
  const float heading = heading_to(from_, r_.note.aim);
  float low = wanted / static_cast<float>(frames), high = low * 3.0f;
  if (((rate_ * 60.0f) * 60.0f) / 1000.0f * low < 5.0f) low = 0.0f;
  const float tangent = math::crt_tan(rise * kRadiansPerDegree);
  flight_.simplify(false);
  Vec3 v;
  for (int tries = 0; tries < 10; ++tries) {
    const float speed = (high + low) * 0.5f;
    const Vec3 d = along(heading);
    v = {d.x * speed, tangent * speed, d.z * speed};
    launch(v);
    for (int i = 0; i < frames; ++i) flight_.step();
    const float flown = flown2();
    if (std::fabs(std::sqrt(flown) - wanted) < 0.01f || std::fmin(high / 10.0f, 1000.0f / (rate_ * 3600.0f)) >= high - low) break;
    (flown <= wanted2 ? low : high) = speed;
  }
  if (r_.final_rise != 0.0f) v.y = (math::crt_tan(math::wrapped_degrees(r_.final_rise) * kRadiansPerDegree) * 3.5f) / 30.0f;
  return turned_back(v, heading);
}

Vec3 Solver::pass_along_ground() {
  const float wanted = std::sqrt(distance2(from_, r_.note.aim)), heading = heading_to(from_, r_.note.aim);
  const float slower = 2000.0f / (rate_ * 3600.0f), most = per_frame(r_.most_speed);
  const float most_height = r_.arrival_height == 0.0f ? 1.5f : std::fmax(0.6f, r_.arrival_height);
  const float ceiling = math::ramp_up(wanted, 15.0f, 45.0f) * 3.3f + 3.2f;
  float rise = r_.rise, speed = wanted / static_cast<float>(static_cast<uint32_t>(r_.frames));
  float least_factor = 2.0f, most_factor = 0.0f;  // the corrections used so far, above and below 1
  Vec3 v = aimed(heading, rise, speed);
  for (int tries = 0; tries < 30; ++tries) {
    launch(v);
    float peak = 0.0f;
    bool too_high = false;
    for (uint32_t i = 0; i < static_cast<uint32_t>(r_.frames); ++i) {
      flight_.step();
      peak = std::fmax(flight_.position().y, peak);
      if (flight_.position().y > ceiling) too_high = true;
    }
    const float flown = std::sqrt(flown2()), above = flight_.position().y - most_height, missed = std::fabs(wanted - flown);
    bool slow_enough = true;  // the original can switch this limit off by a constant (Throughpass, byte 308), which ships as on
    if ((wanted > flown || missed < 1.0f) && speed_of(flight_.velocity()) * kKmhPerMps > r_.most_arrival_speed) slow_enough = speed - slower <= 0.0f;
    if ((!too_high && missed <= 0.06f && above <= 0.1f && slow_enough) || flown <= 0.01f) break;

    speed = speed_of(v);
    float factor = wanted / flown;
    if (!slow_enough) {
      if (factor <= 1.0f) most_factor = std::fmax(factor, most_factor);
      else least_factor = std::fmin(factor, least_factor);
      speed = speed - slower;
      v = aimed(heading, rise, speed);
    } else if (too_high) {
      rise = std::fmax(10.0f, rise - (math::ramp_up(peak, 5.0f, 8.0f) * 8.0f + 0.5f));
      v = aimed(heading, rise, speed);
    } else if (above > 2.0f || (above > 0.1f && std::fabs(factor - 1.0f) < 0.2f)) {
      rise = rise - (math::ramp_up(above, 0.5f, 2.0f) * 6.5f + 0.5f);
      v = aimed(heading, rise, speed);
    } else {
      if (factor <= 1.0f ? factor > most_factor : least_factor > factor) (factor <= 1.0f ? most_factor : least_factor) = factor;
      else factor = (factor + 1.0f) * 0.5f;
      v = scaled(v, factor);
      if (speed_of(v) > most) v = aimed(heading, rise, most);
    }
  }
  return turned_back(v, heading);
}

Vec3 Solver::lofted_pass() {
  const float heading = math::wrapped_degrees(heading_to(from_, r_.note.aim));
  const Vec3 way = along(heading);
  const float body = s_.receiver_height, chest = body * 0.85f, waist = body * 0.6f <= chest ? std::fmax(0.0f, body * 0.6f) : chest;
  const float distance = std::sqrt(distance2(from_, r_.note.aim)), distance_share = math::ramp_up(distance, 5.0f, 45.0f);
  const int frames = r_.frames;

  // How high the pass goes, and how high it has to go at least.
  float peak;
  if (r_.low_loft != 0) peak = ((math::ramp_up(distance, 14.0f, 30.0f) * 100.0f) * 0.39999998f) / 100.0f + 1.2f;
  else if (distance >= 30.0f) peak = (((math::ramp_up(distance, 30.0f, 50.0f) * 100.0f) * 1.8000002f) / 100.0f + 5.2f) - r_.flatness * 0.7f;
  else if (distance >= 15.0f) peak = (((math::ramp_up(distance, 15.0f, 30.0f) * 100.0f) * 2.2999997f) / 100.0f + 2.9f) - r_.flatness * 0.5f;
  else peak = ((math::ramp_up(distance, 5.0f, 15.0f) * 100.0f) * 1.7f) / 100.0f + 1.2f;
  if (r_.clears_opponent) peak = std::fmax(peak, math::ramp_up(distance, 14.0f, 25.0f) * 1.3f + 3.7f);
  float least_peak = 0.0f;
  if (r_.low_loft == 0) least_peak = (((distance_share * 100.0f) * (s_.low_lofted_pass ? 3.5f : 4.2f)) / 100.0f + 1.5f) - distance_share * r_.flatness;
  if (r_.clears_opponent) least_peak = std::fmax(least_peak, peak - 0.5f);

  const float reach2 = square((math::ramp_up(distance, 18.0f, 40.0f) * 0.4f + 0.3f) + distance);
  const float most_flat = table_sine(100.0f, 1.0f) * r_.most_speed;
  const bool dropping = (s_.weighted_pass && spin_.x < -4.0f) || s_.low_lofted_pass;
  const auto frames_of = [this](float seconds) { return static_cast<int>(static_cast<int64_t>(rate_ * seconds + 0.5f)); };
  const int longest = frames_of(4.0f), half = static_cast<int>(static_cast<float>(frames) * 0.5f);
  const auto launch_kmh = [&](float flat, float up) {
    const float f = per_frame(flat);
    flight_.launch(from_, {(way.x * f) * rate_, per_frame(up) * rate_, (way.z * f) * rate_});
  };
  const auto two_steps = [this] { flight_.step(1.0f / rate_ + 1.0f / rate_); };

  // First the vertical speed that gives the peak.
  const float flat_guess = ((((rate_ * 60.0f) * 60.0f) / 1000.0f) * (distance / static_cast<float>(frames))) * 1.365f;
  float flat_low = flat_guess <= most_flat ? std::fmax(0.0f, flat_guess) : most_flat;
  const float up_guess = std::sqrt((peak + peak) * 9.8f);
  float up_low = (up_guess * 3.6f) * 0.4f, up_high = (up_guess * 3.6f) * 1.4f, up = 0.0f;
  for (int tries = 0; tries < 10; ++tries) {
    up = (up_high + up_low) * 0.5f;
    launch_kmh(flat_low, up);
    int rising = 0, bounces = 0;
    float top = 0.0f;
    for (int i = 0; i < longest; ++i) {
      const float before = flight_.velocity().y;
      two_steps();
      if (before < 0.0f && flight_.velocity().y > 0.0f) ++bounces;
      if (flight_.position().y <= top) break;
      rising = i;
      top = flight_.position().y;
    }
    if (std::fabs(top - peak) < kBallRadius) {
      if (r_.low_loft != 0 || half - 1 > rising || flat_low <= 25.0f) break;
      flat_low = flat_low + -2.0f;
      continue;
    }
    if (up_high - up_low < 1.0f) break;
    const bool too_long = bounces == 0 && rising >= static_cast<int64_t>(static_cast<float>(half - 1) * 0.85f);
    if (too_long) flat_low = flat_low + -2.0f;
    if (top > peak) up_high = up;
    else if (!too_long) up_low = up;
  }

  // Then the speed along the pitch that brings it to the receiver.
  flat_low = flat_low * 0.6f;
  float flat_high = most_flat, flat = 0.0f;
  bool arrived = false;
  for (int tries = 0; tries < 10;) {
    flat = (flat_high + flat_low) * 0.5f;
    launch_kmh(flat, up);
    int change = 0, turned = 0, i = 0;  // change: -1 slower, 1 faster
    bool over = false, bounced = false;
    while (true) {
      const float before = flight_.velocity().y;
      two_steps();
      const float now = flight_.velocity().y, flown = flown2();
      if (before < 0.0f && now > 0.0f) bounced = true;
      if (!bounced && before >= 0.0f && now < 0.0f) turned = i;
      if (flown > reach2) {
        over = true;
        break;
      }
      if (i >= longest) change = 1;
      if (++i > longest) break;
    }
    if (over) {
      const bool late_peak = turned >= static_cast<int>(static_cast<int64_t>(static_cast<float>(i) * 0.7f));
      if (!bounced && (late_peak || turned == 0 || flight_.position().y > 1.0f)) up = up + -1.0f;
      if (flight_.position().y > 1.5f && !bounced && late_peak) change = -1;
      else if (i > half) change = 1;
      else change = -1, arrived = true;
    }
    if (!(flat_high - flat_low >= 0.5f)) break;
    if (change == -1) flat_high = flat;
    else if (change == 1) flat_low = flat;
    else break;
    ++tries;
  }
  if (!arrived) flat = flat_high;

  // Then both together, judged by height and time at the receiver.
  up_low = up * 0.5f, up_high = up * 1.5f;
  for (int tries = 0; tries < 10; ++tries) {
    up = (up_high + up_low) * 0.5f;
    launch_kmh(flat, up);
    int top_at = 0, there_at = 0, bounces = 0;
    float top = 0.0f;
    for (int i = 0; i < 500; ++i) {
      const float before = flight_.velocity().y;
      flight_.step();
      if (before < 0.0f && flight_.velocity().y > 0.0f) ++bounces;
      if (flight_.position().y > top) top = flight_.position().y, top_at = i;
      if (flown2() >= reach2) {
        there_at = i;
        break;
      }
    }
    const float height = flight_.position().y;
    const auto off_time = [&] { return static_cast<int>(static_cast<float>(std::abs(there_at - frames))); };
    if (up_high - up_low < 0.5f) {
      if (tries >= 6 || height <= chest) break;
      if (tries > 3 && body > height && std::fabs(top - peak) < 0.5f && off_time() < frames_of(0.06f)) break;
      up_low = up_low * 0.4f;
      up_high = up_high * 1.1f;
      flat = flat - std::fmax(1.0f, std::fabs(height - chest) * 1.3f);
      continue;
    }

    const float late = math::ramp_up(static_cast<float>(std::abs(there_at - frames)), static_cast<float>(frames_of(0.02f)), static_cast<float>(frames_of(0.4f)));
    // Too slow for its height after all: the last correction of most branches.
    const auto faster_when_late = [&] {
      if (there_at > frames && (body > height || bounces != 0) && static_cast<float>(there_at) * 0.6f > static_cast<float>(top_at))
        flat = flat + 0.5f > most_flat ? most_flat : std::fmax(0.0f, flat + 0.5f);
    };
    const auto raise_flat = [&](float by) { flat = flat + by <= most_flat ? std::fmax(0.0f, flat + by) : most_flat; };

    const Vec3& v = flight_.velocity();
    if (std::sqrt((v.x * v.x + v.y * v.y) + v.z * v.z) * 3.6f > r_.most_arrival_speed) {
      if (least_peak > top || std::fabs(top - least_peak) < 0.7f) {
        flat = flat + -2.0f;
        if (chest > height) up_low = up;
      } else {
        up_high = up;
        if (there_at < frames) flat = flat + -0.5f;
      }
      faster_when_late();
      continue;
    }
    if (((peak - least_peak) * 50.0f) / 100.0f + least_peak > top && waist > height && there_at < frames + frames_of(0.06f)) {
      up_low = up;
      faster_when_late();
      continue;
    }
    if (bounces != 0 && height < 1.5f && peak > top && there_at < frames + frames_of(0.08f)) {
      up_low = up;
      if (peak > least_peak && there_at > frames) peak = peak + -0.2f;
      faster_when_late();
      continue;
    }
    if (height > waist && (top > least_peak || height > body + 0.2f)) {
      if (least_peak > top) {
        flat = flat + -1.0f;
        up_low = up;
      } else if (bounces != 0 && v.y > 0.0f && peak - 0.1f > top) {
        up_low = up;
      } else if (there_at < frames && peak - 0.5f > top) {
        flat = flat + -1.0f;
      } else {
        up_high = up;
        if (there_at < frames) flat = flat + -1.0f;
        else if (peak > top && (bounces != 0 || height < 0.5f)) raise_flat(late * 3.5f + 1.0f);
      }
      faster_when_late();
      continue;
    }
    if (top > peak) {
      up_high = up;
      if (there_at < frames) flat = flat + -0.5f;
      faster_when_late();
      continue;
    }
    if (top > (least_peak + peak) * 0.5f && body > height && there_at >= frames && off_time() > frames_of(0.06f)) {
      raise_flat((late + late) + 1.0f);
      continue;
    }
    if (!(top <= least_peak || there_at < frames || height <= 2.0f)) break;
    if (dropping && top > 4.0f && off_time() < frames_of(0.06f) && height < 1.2f) break;
    if (height > body - 0.4f && there_at < frames) flat = flat + -1.0f;
    up_low = up;
    if (height > waist && bounces == 0) flat = flat + -1.0f;
    faster_when_late();
  }
  const float f = per_frame(flat);
  return turned_back({f * way.x, per_frame(up), f * way.z}, heading);
}

// Straight there: gravity alone, no air.
Vec3 Solver::throw_velocity(const Vec3& target) const {
  const float frame = 1.0f / rate_, frames = static_cast<float>(r_.bounce_frames);
  const float distance = std::sqrt(distance2(from_, target));
  const Vec3 d = along(heading_to(from_, target));
  const float rise = (std::fmax(target.y - kBallRadius, kBallRadius) - from_.y) / frames;
  return {(d.x * distance) / frames, rise + (((frame * kGravity) * frame) * 0.5f) * frames, (d.z * distance) / frames};
}

Vec3 Solver::bounce_free() {
  const Vec3 target{r_.note.aim.x, target_height(), r_.note.aim.z};
  flight_.simplify(false);
  Vec3 v = throw_velocity(target);
  for (int tries = 0; tries < 10; ++tries) {
    launch(v);
    for (int i = 0; i < r_.bounce_frames; ++i) flight_.step();
    const Vec3 miss = target - flight_.position();
    if ((miss.y * miss.y + miss.x * miss.x) + miss.z * miss.z <= 0.010000001f) break;
    const float n = static_cast<float>(tries), more = !(n > 0.0f) ? 1.0f : n < 5.0f ? (n - 5.0f) / -5.0f : 0.0f;
    const float gain = (more * 0.3f + 1.0f) / static_cast<float>(r_.bounce_frames);
    v = {miss.x * gain + v.x, miss.y * gain + v.y, miss.z * gain + v.z};
  }
  return v;
}

// Frames until a ball that starts at `start` with the vertical speed `rise` has bounced `bounces` times, keeping the share `kept` of its
// speed each time, and passes the height `end`: 0 on the way up, 1 on the way down, 2 at the last top.
float Solver::bounce_time(float rise, float start, float end, int bounces, float kept, int arrival) const {
  const float frame_gravity = (1.0f / rate_) * ((1.0f / rate_) * kGravity), n = static_cast<float>(bounces);
  const float landing = std::sqrt((frame_gravity + frame_gravity) * start + rise * rise);
  float last = 0.0f;
  if (arrival != 2) {
    last = std::sqrt(std::fabs((math::crt_pow(kept, n + n) * landing) * landing - (frame_gravity + frame_gravity) * end));
    if (arrival == 0) last = last * -1.0f;
  }
  float between = 0.0f;
  for (int i = 1; i < bounces; ++i) between = between + math::crt_pow(kept, static_cast<float>(i));
  return ((((math::crt_pow(kept, n) + 1.0f) + (between + between)) * landing + rise) + last) / frame_gravity;
}

Vec3 Solver::bounce_in_time() {
  if (r_.bounces == 0) return bounce_free();
  constexpr int kMostBounces = 10;
  const int bounces = r_.bounces < kMostBounces ? r_.bounces : kMostBounces;
  if (bounces < 0) throw std::invalid_argument("kick with a negative number of bounces");
  const int surface = s_.path.surface > 5 ? 1 : s_.path.surface;
  const float kept = s_.constants.bound_rate.at(static_cast<size_t>(surface));
  const Vec3 target{r_.note.aim.x, target_height(), r_.note.aim.z};
  const float frames = static_cast<float>(r_.bounce_frames);
  const float start = std::fmax(from_.y - kBallRadius, kBallRadius), end = std::fmax(target.y - kBallRadius, kBallRadius);
  const float frame_gravity = (1.0f / rate_) * ((1.0f / rate_) * kGravity), n = static_cast<float>(bounces);

  // The vertical speed at the start, from the time all bounces take.
  const float drop = end / math::crt_pow(kept, n + n) - start;
  const float least = drop > 0.0f ? std::sqrt((frame_gravity + frame_gravity) * drop) : 0.0f;
  const auto off_time = [&](float rise, int arrival) { return std::fabs(frames - bounce_time(rise, start, end, bounces, kept, arrival)); };
  float low, high = least, low_miss, high_miss;
  int arrival = 2;
  if (frames <= bounce_time(least, start, end, bounces, kept, 2)) {
    low = 0.0f;
    high_miss = off_time(least, 2);
    low_miss = off_time(0.0f, 2);
  } else {
    arrival = r_.rising_arrival ? 0 : 1;
    low = least;
    high = least + least;
    low_miss = high_miss = off_time(least, 2);
    if (static_cast<double>(high - least) < 0.000001) high = (1.0f / rate_) * 0.27777776f + least;
    for (int i = 0; i < 10; ++i) {
      high_miss = off_time(high, arrival);
      if (high_miss - 10.0f > low_miss) break;
      high = high + high;
    }
  }
  for (int i = 0; i < 10; ++i) {
    const float middle = (high + low) * 0.5f, miss = off_time(middle, arrival);
    if (high_miss > low_miss) high = middle, high_miss = miss;
    else if (low_miss > high_miss) low = middle, low_miss = miss;
    if (miss < 1.0f || std::fabs(high - low) < 0.000001f) break;
  }
  const float rise = (high + low) * 0.5f;

  // The way in every flight, each slower by what a bounce takes; together they have to give the distance.
  const float distance = std::sqrt(distance2(from_, target));
  const float landing = std::sqrt((frame_gravity + frame_gravity) * start + rise * rise);
  std::array<float, kMostBounces + 1> flights{};
  flights[0] = (landing + rise) / frame_gravity;
  for (int i = 1; i < bounces; ++i) flights[static_cast<size_t>(i)] = ((math::crt_pow(kept, static_cast<float>(i)) * 2.0f) * landing) / frame_gravity;
  float left = frames, sum = 0.0f, share = 1.0f;
  for (int i = 0; i < bounces; ++i) left = left - flights[static_cast<size_t>(i)];
  flights[static_cast<size_t>(bounces)] = left;
  for (int i = 0; i <= bounces; ++i, share = share * kept) sum = sum + share * flights[static_cast<size_t>(i)];
  if (std::fabs(sum) <= 0.01f) sum = -0.01f;  // also for a small positive sum, as in the original
  const float heading = heading_to(from_, target), flat = distance / sum;
  const Vec3 d = along(heading);
  Vec3 v{d.x * flat, rise, d.z * flat};

  flight_.simplify(true);
  float least_factor = 2.0f, most_factor = 0.0f;
  for (int tries = 0; tries < 5; ++tries) {
    launch(v);
    for (int i = 0; frames > static_cast<float>(i); ++i) flight_.step();
    const float flown = std::sqrt(flown2());
    if (std::fabs(distance - flown) <= 0.1f || flown < 0.1f) break;
    float factor = distance / flown;
    if (factor <= 1.0f ? factor > most_factor : least_factor > factor) (factor <= 1.0f ? most_factor : least_factor) = factor;
    else factor = (factor + 1.0f) * 0.5f;
    v = turned_back({factor * v.x, v.y, factor * v.z}, heading);
  }
  return v;
}

Vec3 Solver::arrive_with_speed() {
  const float height = target_height(), wanted2 = distance2(from_, r_.note.aim), arrival = r_.arrival_speed * 0.2777778f;
  const float heading = heading_to(from_, r_.note.aim);
  float speed_low = r_.least_start_speed, speed_high = r_.most_start_speed, rise_low = r_.least_rise, rise_high = r_.most_rise;
  float speed = (speed_high + speed_low) * 0.5f;
  Vec3 v;
  for (int tries = 0; tries < 50; ++tries) {
    const float rise = (rise_high + rise_low) * 0.5f;
    v = aimed_kmh(heading, rise, speed * 1000.0f);
    launch(v);
    int touches = 0;
    float peak = 0.0f;
    for (int i = 0; i < 250; ++i) {
      flight_.step();
      if (flight_.position().y == kBallRadius) ++touches;
      peak = std::fmax(flight_.position().y, peak);
      const float left = wanted2 - flown2();
      if (std::fabs(left) < 0.1f || left < 0.0f) break;
    }
    const Vec3& now = flight_.velocity();
    const float there = std::sqrt(now.z * now.z + now.x * now.x), above = flight_.position().y - height, off = std::fabs((there - arrival) * 3.6f);
    if (off < 1.0f && std::fabs(above) < kBallRadius) break;

    enum { Raise, Lower, Speed } next = above <= 0.0f ? Raise : Lower;
    if (rise_high - rise_low < 0.5f) {
      if (speed_high - speed_low < 1.0f) break;
      next = Speed;
    } else if (speed_high - speed_low >= 1.0f) {
      if (there > arrival && height > peak) next = Raise;
      else if (arrival > there && touches == 0 && above > 0.0f) next = Lower;
      else if (r_.most_start_speed - speed < 1.0f && there - arrival < 0.0f) next = rise <= 30.0f ? Raise : Lower;
      else if (off >= 3.0f || (std::fabs(above) <= 0.5f && (std::fabs(above) <= 0.3f || off >= 2.0f))) next = Speed;
    }
    if (next == Speed) {
      (arrival <= there ? speed_high : speed_low) = speed;
      speed = (speed_high + speed_low) * 0.5f;
      continue;
    }
    float& limit = next == Raise ? rise_low : rise_high;
    limit = rise * 0.75f + limit * 0.25f;
    speed_high = r_.most_start_speed, speed_low = r_.least_start_speed;
  }
  return turned_back(v, math::wrapped_degrees(heading));
}

Vec3 Solver::fixed_speed() {
  constexpr float kNearGround = 0.21737187f;
  const float height = target_height(), wanted2 = distance2(from_, r_.note.aim), heading = heading_to(from_, r_.note.aim);
  const bool ground = height <= kNearGround && from_.y <= kNearGround;
  float low = r_.fixed_least_rise, high = r_.fixed_most_rise;
  Vec3 v;
  for (int tries = 0; tries < 50; ++tries) {
    const float rise = !ground ? (high + low) * 0.5f : std::fabs(low) <= std::fabs(high) ? high * 0.25f + low * 0.75f : high * 0.75f + low * 0.25f;
    v = aimed_kmh(heading, rise, r_.fixed_speed * 1000.0f);
    launch(v);
    int touches = 0, first_touch = -1;  // square metres, whole
    for (int i = 0; i < 250; ++i) {
      flight_.step();
      const float flown = flown2();
      if (flight_.position().y == kBallRadius) {
        ++touches;
        if (first_touch < 0) first_touch = static_cast<int>(flown);
      }
      if (wanted2 - flown < 0.0f) break;
    }
    const float above = flight_.position().y - height;
    bool raise = !ground && touches > 0 && wanted2 * 0.25f > static_cast<float>(first_touch);
    if (!raise) {
      if (std::fabs(above) < kBallRadius || high - low < 0.5f) break;
      raise = touches != 0 || (!ground && above <= 0.0f && rise < 30.0f);
    }
    if (raise) {
      low = rise * 0.75f + low * 0.25f;
      continue;
    }
    high = rise * 0.75f + high * 0.25f;
    if (ground && rise - low < 0.01f) break;
  }
  return turned_back(v, math::wrapped_degrees(heading));
}

Vec3 Solver::shot_at_height() {
  from_ = s_.path.point(0).position;
  const float wanted2 = distance2(from_, r_.note.aim), heading = heading_to(from_, r_.note.aim);
  const float arrival = r_.shot_arrival_speed, crossing = r_.shot_height;
  float high = r_.shot_most_speed, low = r_.shot_least_speed, speed = (low + high) * 0.5f, rise = math::wrapped_degrees(r_.shot_rise);
  const float least_rise = math::wrapped_degrees(r_.shot_least_rise), most_rise = math::wrapped_degrees(rise + 8.0f);
  Vec3 v;
  for (int tries = 0; tries < 64; ++tries) {
    const bool early = tries <= 3;
    speed = std::fmin(high, std::fmax(low, speed));
    v = aimed(heading, rise, speed);
    flight_.launch(from_, v);
    int bounces = 0;
    float peak = 0.0f;
    for (int i = 0; i < 250; ++i) {
      const float before = flight_.velocity().y;
      flight_.step(2.0f / rate_);
      peak = std::fmax(flight_.position().y, peak);
      if (flown2() > wanted2) break;
      if (before < 0.0f && flight_.velocity().y > 0.0f) ++bounces;
    }
    const Vec3& at = flight_.position();
    const float there = speed_of(flight_.velocity());

    if (r_.shot_kind == KickRecord::kLowShot && peak > 1.7f) {
      rise = math::wrapped_degrees(rise + -1.0f);
      continue;
    }
    if (there > arrival - 1.865f && arrival + 1.865f > there) {
      if (r_.note.aim.y - 0.36f > at.y) {
        speed = speed + (early ? 0.47f : 0.23f);
        continue;
      }
      if (bounces != 0) {
        speed = speed + 0.93f;
        continue;
      }
      if (crossing - 0.38f > at.y) {
        speed = speed + 0.23f;
        continue;
      }
      if (crossing > at.y) break;
    }
    if (crossing >= at.y && there > arrival - 1.865f) {
      if (crossing - 0.375f <= at.y) break;
      speed = speed + 0.23f;
      continue;
    }
    if (at.y <= crossing) {  // too low and too slow
      // The original first asks for a fast ball over the edge of the pitch. No ball that gets here is fast, so nothing is left out.
      if (early) {
        low = speed;
        speed = (speed + high) * 0.5f + 0.46f;
        if (speed > high) {
          speed = high;
          if (r_.note.aim.y - 0.6f > at.y) rise = math::wrapped_degrees(rise + 1.0f);
        }
      } else if (r_.note.aim.y - 0.6f <= at.y || speed < high) {
        speed = speed + 0.23f;
      } else if (rise < most_rise) {
        rise = math::wrapped_degrees(rise + 1.0f);
      } else {
        break;
      }
      continue;
    }
    if (bounces != 0) {
      speed = speed + 0.47f;
    } else if (arrival > there + 7.46f && std::fabs(at.y - crossing) < 1.2f) {
      rise = math::wrapped_degrees(rise + -1.0f);
      speed = speed + 0.47f;
    } else if (there + 3.73f > arrival && rise > least_rise) {
      rise = math::wrapped_degrees(rise + -2.0f);
    } else if (early) {
      high = speed;
      speed = (speed + low) * 0.5f;
    } else if (low <= speed - 0.23f || rise <= 5.0f || at.y <= crossing + 0.3f) {
      speed = speed - 0.23f;
    } else {
      rise = math::wrapped_degrees(rise + -0.5f);
    }
  }
  v = turned_back(v, heading);
  return {v.x / rate_, v.y / rate_, v.z / rate_};
}

Vec3 Solver::lob() {
  const float height = std::fmax(r_.note.aim.y, 0.11955453f), wanted2 = distance2(from_, r_.note.aim);
  const float heading = heading_to(from_, r_.note.aim), kmh = 1000.0f / (rate_ * 3600.0f);
  float up = std::sqrt(r_.lob_peak * 19.6f) * 3.6f, flat = (r_.lob_most_speed + r_.lob_least_speed) * 0.5f;
  const Vec3 d = along(heading);
  for (int pass = 0; pass < 2; ++pass) {  // the first one with coarse steps
    const bool fine = pass != 0;
    const float seconds = (1.0f / rate_) * (fine ? 2.0f : 4.0f), close = fine ? 1.5f : 3.0f;
    const float middle = up;
    up = up * 1.5f;
    float low = middle * 0.5f, high = up;
    const float f = per_frame(flat);
    const float x = table_sine(math::wrapped_degrees(heading), f), z = table_sine(math::wrapped_degrees(heading) + 90.0f, f);
    int top_at = 0;
    for (int tries = 0; tries < 15; ++tries) {
      up = (high + low) * 0.5f;
      flight_.launch(from_, {x * rate_, rate_ * per_frame(up), z * rate_});
      float top = 0.0f;
      for (int i = 0; i < 250; ++i) {
        flight_.step(seconds);
        if (flight_.position().y <= top) {
          top_at = i;
          break;
        }
        top = flight_.position().y;
      }
      if (std::fabs(top - r_.lob_peak) < kBallRadius || close > high - low) break;
      (top <= r_.lob_peak ? low : high) = up;
    }

    float slow = r_.lob_least_speed, fast = r_.lob_most_speed;
    if (fine) {
      const auto limited = [&](float v) { return v <= r_.lob_most_speed ? std::fmax(r_.lob_least_speed, v) : r_.lob_most_speed; };
      slow = limited(flat * 0.5f), fast = limited(flat * 1.5f);
    }
    for (int tries = 0; tries < 15; ++tries) {
      flat = (fast + slow) * 0.5f;
      flight_.launch(from_, {((d.x * flat) * kmh) * rate_, (kmh * up) * rate_, ((d.z * flat) * kmh) * rate_});
      int fell = 0;  // -1 beyond the target, 1 before it
      for (int i = 0; i < 250; ++i) {
        const float before = flight_.position().y;
        flight_.step(seconds);
        if (flown2() > wanted2) {
          fell = -1;
          break;
        }
        const float now = flight_.position().y;
        if (i >= top_at && ((height >= now && before >= height) || now <= 0.11868593f)) {
          fell = 1;
          break;
        }
      }
      if (close > fast - slow || fell == 0) break;
      (fell == -1 ? fast : slow) = flat;
    }
  }
  const Vec3 v{kmh * (d.x * flat), kmh * up, kmh * (d.z * flat)};
  launch(v);
  for (int i = 0; i < 250; ++i) {
    flight_.step((1.0f / rate_) * 3.0f);
    if (flown2() > wanted2) break;
  }
  return turned_back(v, math::wrapped_degrees(heading));
}

Vec3 Solver::drop_at_time() {
  const float heading = heading_to(from_, r_.note.aim), wanted2 = distance2(from_, r_.note.aim);
  const Vec3 way = along(math::wrapped_degrees(heading));
  const int frames = r_.drop_frames;
  const float most = 100000.0f / (rate_ * 3600.0f);
  float flat = 0.0f, up = 0.0f;
  for (int pass = 0; pass < 2; ++pass) {
    float low = -100000.0f / (rate_ * 3600.0f), high = most;
    for (int tries = 0; tries < 10; ++tries) {
      up = (high + low) * 0.5f;
      flight_.launch(from_, {(way.x * flat) * rate_, rate_ * up, (way.z * flat) * rate_});
      int touches = 0;
      for (int i = 0; i < frames; ++i) {
        flight_.step();
        if (flight_.position().y == kBallRadius) ++touches;
      }
      bool raise = false;
      if (frames > 0 && touches != 0) {
        raise = touches != 1 || flight_.velocity().y < 0.0f;
        if (!raise && r_.note.aim.y - flight_.position().y <= 0.01f) {
          if (flight_.position().y - r_.note.aim.y <= 0.01f) break;
          raise = true;
        }
      }
      (raise ? low : high) = up;
    }
    low = 0.0f, high = most;
    for (int tries = 0; tries < 10; ++tries) {
      flat = (high + low) * 0.5f;
      flight_.launch(from_, {(way.x * flat) * rate_, up * rate_, (way.z * flat) * rate_});
      for (int i = 0; i < frames; ++i) flight_.step();
      if (1000.0f / (rate_ * 3600.0f) > high - low) break;
      (flown2() <= wanted2 ? low : high) = flat;
    }
  }
  const Vec3 v{flat * way.x, up, flat * way.z};
  launch(v);
  for (int i = 0; i < frames; ++i) flight_.step((1.0f / rate_) * 3.0f);
  return turned_back(v, math::wrapped_degrees(heading));
}

Vec3 wanted_spin(const KickRecord& record, float natural_roll) {
  float roll = -0.7f;
  if (record.has_roll) roll = record.roll;
  else if (record.kind == 2 || record.kind == 3) roll = -natural_roll;
  else if (record.kind == 4) roll = natural_roll * -0.4f;
  else if (record.kind == 6) roll = natural_roll;
  return {roll, record.has_side_spin ? record.side_spin : 0.0f, record.spin_about_flight};
}
}  // namespace

Kick solve_kick(const KickRecord& record, const KickSetting& setting) {
  Kick kick;
  kick.spin = wanted_spin(record, setting.constants.natural_roll);
  Solver solver(record, setting, kick.spin);
  switch (record.method) {
    case KickMethod::ReachInTime:
      if (record.kind != KickRecord::kPass) kick.velocity = solver.reach_in_time();
      else kick.velocity = record.arrival_height <= 0.0f ? solver.pass_along_ground() : solver.lofted_pass();
      break;
    case KickMethod::BounceInTime: kick.velocity = solver.bounce_in_time(); break;
    case KickMethod::ArriveWithSpeed: kick.velocity = solver.arrive_with_speed(); break;
    case KickMethod::FixedSpeed: kick.velocity = solver.fixed_speed(); break;
    case KickMethod::Given: kick.velocity = record.given_velocity; break;
    case KickMethod::Falls: case KickMethod::None: break;
    case KickMethod::ShotAtHeight: kick.velocity = solver.shot_at_height(); break;
    case KickMethod::Lob: kick.velocity = solver.lob(); break;
    case KickMethod::DropAtTime: kick.velocity = solver.drop_at_time(); break;
  }
  return kick;
}

KickRecord as_given(KickRecord record, const Kick& kick) {
  record.method = KickMethod::Given;
  record.given_velocity = kick.velocity;
  record.has_roll = record.has_side_spin = true;
  record.roll = kick.spin.x, record.side_spin = kick.spin.y, record.spin_about_flight = kick.spin.z;
  return record;
}

}  // namespace pes::match
