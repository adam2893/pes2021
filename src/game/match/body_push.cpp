#include "match/body_push.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "match/player_move_rules.h"

namespace pes::match {
namespace {

constexpr float kComputed = -1.0f;
// Share by footing: row his own, column the other's. 0x142648900.
constexpr std::array<std::array<float, 7>, 7> kShares{{{kComputed, 1.0f, 0.8f, 0.1f, 1.0f, kComputed, kComputed},
                                                       {0, 0, 0, 0, 0, 0, 0},
                                                       {0.2f, 1.0f, kComputed, 0.1f, 1.0f, 0.2f, 0.2f},
                                                       {0.9f, 1.0f, 0.9f, 1.0f, 1.0f, 0.9f, 0.9f},
                                                       {0, 1.0f, 0, 0, kComputed, kComputed, kComputed},
                                                       {kComputed, 1.0f, 0.8f, 0.1f, kComputed, kComputed, kComputed},
                                                       {kComputed, 1.0f, 0.8f, 0.1f, kComputed, kComputed, kComputed}}};

float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

Vec3 half_line(const Trunk& t) {
  const anim::Point p = anim::turned(t.turned, {0, kTrunkLength / 2, 0});
  return {p.x, p.y, p.z};
}

// 0 at 5 km/h, 1 at 13.5.
float hurry(const Vec3& step, float rate) {
  const float kmh = rate * 60.0f * 60.0f / 1000.0f * std::sqrt(step.z * step.z + step.x * step.x);
  if (!(kmh > 5.0f)) return 0;
  return kmh >= 13.5f ? 1.0f : (kmh - 5.0f) / 8.5f;
}

float strength_of(const BodyInContact& b) {
  float s = static_cast<float>(b.strength);
  s += b.dodges ? -20.0f : b.off_balance ? -15.0f : 0.0f;
  return b.footing == Footing::shields ? s + -15.0f : s;
}

// From the way of the push to another way, -180 to 180.
float turn_to(const Vec3& push, float way) { return math::turn(math::direction_degrees(push), way); }
float against(const Vec3& run) { return wrapped_sum(math::direction_degrees(run), 180.0f); }

// Nearly from the front, seen from the two runs together: a little aside.
Vec3 turned_for_owner(const Vec3& push, const BodyInContact& own, const BodyInContact& other) {
  const float to = turn_to(push, against(own.expected - other.expected)), by = std::fabs(to);
  if (!(by < 90.0f)) return push;
  const float aside = (1.0f - (1.0f - by / 90.0f) * 0.5f) * by - by;
  return math::turned(push, math::wrapped_degrees(to < 0 ? -1.0f * aside : aside));
}

// Straight against his own run, or else along with the other's.
Vec3 turned_early(const Vec3& push, const BodyInContact& own, const BodyInContact& other) {
  float to = turn_to(push, against(own.expected - own.shifted));
  if (std::fabs(to) > 90.0f) to = turn_to(push, math::direction_degrees(other.expected));
  const float by = std::fabs(to);
  if (!(by < 90.0f)) return push;
  return math::turned(push, math::wrapped_degrees((by <= 45.0f ? 1.0f : (by - 90.0f) / (45.0f - 90.0f)) * to));
}

}  // namespace

std::optional<Overlap> overlap(const Trunk& own, const Trunk& other) {
  const Vec3 a = half_line(own), b = half_line(other), between = own.middle - other.middle;
  const float aa = dot(a, a), ab = dot(a, b), bb = dot(b, b), am = dot(a, between), bm = dot(b, between);
  const auto within = [](float v) { return std::clamp(v, -1.0f, 1.0f); };
  // Nearest points of the two lines, in halves of their length from the middle.
  const float apart = aa * bb - ab * ab;
  float s = apart > 1e-9f ? within((ab * bm - bb * am) / apart) : 0.0f;
  const float t = within((ab * s + bm) / bb);
  s = within((ab * t - am) / aa);
  const Vec3 way = plus(plus(between, s, a), -t, b);
  const float distance = std::sqrt(dot(way, way)), depth = 2 * kTrunkRadius - distance;
  if (depth <= 0 || distance == 0) return {};
  return Overlap{depth, scaled(way, 1 / distance)};
}

// The original has one more rule, for one player close behind the other; its two conditions exclude each other, so it never counts.
float share_of_push(const BodyInContact& own, const BodyInContact& other, float rate) {
  const float fixed = kShares[static_cast<size_t>(own.footing)][static_cast<size_t>(other.footing)];
  if (fixed >= 0) return static_cast<int32_t>(own.footing) == 1 && static_cast<int32_t>(other.footing) == 1 && other.gives_no_way ? 1.0f : fixed;
  const bool mates = own.team == other.team;
  if (mates && own.footing == Footing::shields && other.footing == Footing::usual) return 0;
  if (mates && own.footing == Footing::usual && other.footing == Footing::shields) return 1;
  if (own.footing == Footing::unsteady && other.footing == Footing::unsteady) {
    const auto done = [&](const BodyInContact& b) { return !b.in_touch && b.frame >= 4 * static_cast<int32_t>(rate) / 10; };
    if (done(own) != done(other)) return done(own) ? 0.0f : 1.0f;
  }
  const float mine = strength_of(own), theirs = strength_of(other);
  if (!mates && (own.at_ball || other.at_ball)) return theirs / (theirs + mine);
  const float better = std::max(-30.0f, std::min(mine - theirs, 30.0f)) / 30.0f;
  const float slower = hurry(other.step - other.shifted, rate) - hurry(own.step - own.shifted, rate);
  return 0.5f - slower * 0.35f - (1.0f - std::fabs(slower) * 0.5f) * 0.3f * better;
}

std::optional<Vec3> pushed_by(const BodyInContact& own, std::span<const TrunkContact> contacts, bool early, float rate) {
  Vec3 sum{};
  int32_t count = 0;
  for (const auto& [other, with] : contacts) {
    const bool mates = own.team == other.team;
    const float room = mates ? 0.0f : (kTrunkRadius - other.radius) + (kTrunkRadius - own.radius);
    if (with.depth <= room) continue;
    const Vec3 way = mates                                ? with.away
                     : own.owns_ball || other.owns_ball ? turned_for_owner(with.away, own, other)
                     : early                              ? turned_early(with.away, own, other)
                                                          : with.away;
    const float by = with.depth - room, share = share_of_push(own, other, rate);
    sum = {sum.x + way.x * by * share, sum.y + way.y * by * share, sum.z + way.z * by * share};
    ++count;
  }
  if (count == 0) return {};
  const float n = static_cast<float>(count);
  return Vec3{sum.x / n, sum.y / n, sum.z / n};
}

}  // namespace pes::match
