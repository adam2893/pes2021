#include "match/player_pace.h"

#include <algorithm>
#include <cmath>
#include <iterator>

#include "match/pitch_math.h"
#include "math/ramp.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
using math::ramp_down;
using math::ramp_up;

constexpr float kSmall = 0.9166f, kTall = 1.0833f;  // the clips fit bodies in between
constexpr float kFastPace = 0.6f;                   // above it speeding up is slow work

// Metres per second and pace at the two ends of each piece, from fast to slow.
struct Piece { float speed_to, speed_from, pace_to, pace_from; };
constexpr Piece kPaces[] = {{9.16f, 8.3f, 1.0f, 0.96f},      {8.3f, 7.3f, 0.96f, 0.887f},    {7.3f, 7.1f, 0.887f, 0.871f},   {7.1f, 6.5f, 0.871f, 0.82f},
                            {6.5f, 5.8f, 0.82f, 0.75f},      {5.8f, 5.0f, 0.75f, 0.66f},     {5.0f, 4.3f, 0.66f, 0.555f},    {4.3f, 3.85f, 0.555f, 0.484f},
                            {3.85f, 3.056f, 0.484f, 0.295f}, {3.056f, 1.153485f, 0.295f, 0.15f}};

float small_body(float body) { return body <= kSmall ? 1.0f : body >= kTall ? 0.0f : (body - kTall) / -0.1667f; }

// Ability from 40 to 99 as 0 to 1, after what the last ten percent of short-term energy take away.
float effort(uint8_t ability, uint8_t short_energy) {
  float v = static_cast<float>(ability);
  if (short_energy <= 10) v = v - (10.0f - static_cast<float>(short_energy));
  return v <= 40.0f ? 0.0f : v < 99.0f ? (v - 40.0f) / 59.0f : 1.0f;
}

// How many seconds the player needs for the whole change of pace.
float change_seconds(const Runner& r, float wanted, float now, float highest, float rate) {
  float way = wanted - now;
  if (std::fabs(way) < 0.00000011920929f) way = 0.0f;
  const float share = effort(r.acceleration, r.short_energy), squared = share * share;
  if (now >= kFastPace && wanted > now) return way / ((highest - kFastPace) / (rate * (1.9f - squared * 0.15f))) / rate;
  if (way < 0.0f) return now <= kFastPace && r.work == 2 ? way * -3.0f : (squared * 0.2f - 1.25f) * way;
  return (1.4f - squared * 0.15f) * way;
}
}  // namespace

float highest_pace(const Runner& r) {
  const float tall = r.body <= kSmall ? 0.0f : r.body >= kTall ? 1.0f : (r.body - kSmall) / 0.1667f;
  const float top = 1.0f - tall * 0.08499998f;
  const float energy = static_cast<float>(r.short_energy);
  const float tired = r.short_energy == 0 ? 1.0f : r.short_energy < 20 ? (energy - 20.0f) / -20.0f : 0.0f;
  const float speed = static_cast<float>(r.speed) - tired * 20.0f;
  const float share = speed <= 20.0f ? 0.0f : speed >= 99.0f ? 1.0f : (speed - 20.0f) / 79.0f;
  return top - (0.100000024f - share * share * 0.100000024f);
}

float pace_of_speed(float kmh, float body, int32_t style) {
  const float speed = kmh * 0.2777778f / body;
  for (const Piece& p : kPaces) {
    if (speed < p.speed_from) continue;
    const float share = std::min(1.0f, (speed - p.speed_from) / (p.speed_to - p.speed_from));
    const bool last = &p == std::end(kPaces) - 1;
    const float pace = last && stands_when_slow(style) ? share * 0.295f : (p.pace_to - p.pace_from) * share + p.pace_from;
    return pace <= 1.0f ? std::max(0.0f, pace) : 1.0f;
  }
  return 0.0f;
}

float pace_of_class(int32_t speed_class, int32_t style) {
  constexpr float kPace[] = {0.15f, 0.3f, 0.6f, 1.0f};
  if (speed_class < 0 || speed_class > 3 || (speed_class == 0 && stands_when_slow(style))) return 0.0f;
  return kPace[speed_class];
}

float speed_of_pace(float pace, float body) {
  // Pace where the piece begins, its length, metres per second there and what the piece adds.
  constexpr struct { float from, length, speed, more; } kSpeeds[] = {
      {0.5f, 0.5f, 4.04072f, 4.2533445f}, {0.3f, 0.19999999f, 3.056f, 0.984719992f}, {0.15f, 0.15f, 1.15348494f, 1.90251505f}};
  pace = std::max(pace, 0.15f);
  for (const auto& p : kSpeeds) {
    if (pace < p.from) continue;
    float more = (pace - p.from) / p.length * p.more;
    if (&p != std::begin(kSpeeds)) more = more * body;  // the fastest piece leaves the body out, as the original does
    return body * p.speed + more;
  }
  return 0.0f;
}

float next_pace(const Runner& runner, float wanted, float now, float highest, float rate) {
  wanted = std::min(highest, std::max(0.0f, wanted));
  const float seconds = change_seconds(runner, wanted, now, highest, rate), frame = 1.0f / rate;
  return seconds >= frame ? std::min(highest, std::max(0.0f, frame / seconds * (wanted - now) + now)) : wanted;
}

float steering(bool starting, float pace, float highest, float angle, float rate) {
  const float most = starting ? 0.55f : 3.0f, least = starting ? 0.05f : 0.25f;
  const float share = pace <= 0.5f ? 1.0f : pace >= highest ? 0.0f : (pace - highest) / (0.5f - highest);
  const float limit = (most - least) * share + least, per_frame = 60.0f / rate;
  const float asked = std::fabs(angle) < 0.3f ? 0.0f : angle;
  const float turn = asked > limit ? limit : std::max(-limit, asked);
  if (std::fabs(per_frame * turn) <= std::fabs(angle)) return turn;
  const float rest = angle / per_frame;
  return rest > limit ? limit : std::max(-limit, rest);
}

float start_playback_speed(float body) { return small_body(body) * 0.15f + 0.95f; }

float acceleration_share(const Runner& r, bool marked) { return effort(marked ? r.defence : r.acceleration, r.short_energy); }

float step_playback_speed(float body, float share) { return share * share * 0.1f + 0.95f + small_body(body) * 0.05f; }

}  // namespace pes::match
