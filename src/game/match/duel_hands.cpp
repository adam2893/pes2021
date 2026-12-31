#include "match/duel_hands.h"

#include <cmath>

namespace pes::match {
namespace {

constexpr float kReach = 0.6f;      // metres from the collar
constexpr float kFastest = 3.0f;    // km/h, over the ground and up or down

// Axes of a trunk that may lean: from one side to the other, from belly to head, and to the front.
struct Axes {
  Vec3 side, up, front;
  float length = 0;
  explicit Axes(const HoldingTrunk& t) {
    const Vec3 along = t.head - t.belly;
    length = std::sqrt((along.x * along.x + along.y * along.y) + along.z * along.z);
    up = {along.x / length, along.y / length, along.z / length};
    Vec3 way;
    go(way, t.facing, 1.0f);
    const float with = (way.y * up.y + way.x * up.x) + way.z * up.z;
    front = {way.x - up.x * with, way.y - up.y * with, way.z - up.z * with};
    if (const float size = std::sqrt((front.x * front.x + front.y * front.y) + front.z * front.z); size != 0.0f) front = {front.x / size, front.y / size, front.z / size};
    side = {front.z * up.y - front.y * up.z, front.x * up.z - front.z * up.x, front.y * up.x - front.x * up.y};
  }
  Vec3 seen(const Vec3& v) const {
    const auto along = [&](const Vec3& axis) { return (axis.x * v.x + axis.y * v.y) + axis.z * v.z; };
    return {along(side), along(up), along(front)};
  }
};

struct Spot { float side, up, front; };   // metres, `up` as a part of the way from belly to head
constexpr std::array<Spot, 11> kSpots{{{0.15f, 0.65f, -0.15f}, {-0.15f, 0.65f, -0.15f}, {0.125f, 0.3f, -0.125f}, {-0.125f, 0.3f, -0.125f}, {0.1f, 0.0f, -0.1f}, {-0.1f, 0.0f, -0.1f},
                                       {0.15f, 0.65f, 0.15f}, {-0.15f, 0.65f, 0.15f}, {0.0f, 0.45f, 0.15f}, {0.15f, 0.3f, 0.125f}, {-0.15f, 0.3f, 0.125f}}};
constexpr size_t kBackSpots = 6;    // for either hand; of those in front each hand takes one

float squared(const Vec3& a, const Vec3& b) {
  const Vec3 d = a - b;
  return (d.y * d.y + d.x * d.x) + d.z * d.z;
}

// In front of his own trunk, on the side of this hand.
bool in_front(const Vec3& at, bool left, float length) {
  const float x = left ? at.x : -at.x;
  return x >= 0.1f && x <= 0.4f && at.y >= 0.1f && at.y <= length * 0.7f && at.z >= 0.15f && at.z <= 0.55f;
}

Vec3 at_most(Vec3 way, float most) {
  if (const float up = std::fabs(way.y); up > most) way.y = way.y * (most / up);
  if (const float far = std::sqrt(way.z * way.z + way.x * way.x); far > most) way.x = way.x * (most / far), way.z = way.z * (most / far);
  return way;
}

}  // namespace

std::array<std::optional<Vec3>, 2> hold_opponent(const HoldSituation& s) {
  const Axes own(s.own), other(s.other);
  std::array<std::optional<Vec3>, 2> led;
  for (size_t i = 0; i < led.size(); ++i) {
    const HoldSituation::Hand& hand = s.hands[i];
    if (!hand.holds) continue;
    const bool left = i == 0;
    std::optional<Vec3> on;
    float nearest = 10000.0f;
    for (size_t n = 0; n < kSpots.size(); ++n) {
      if (n >= kBackSpots && n != (left ? 9u : 10u)) continue;
      const Spot& spot = kSpots[n];
      const Vec3 there = ((s.other.belly + spot.side * other.side) + spot.up * other.length * other.up) + spot.front * other.front;
      const float far = squared(hand.now, there);
      if (!(nearest > far) || squared(hand.collar, there) > kReach * kReach || !in_front(own.seen(there - s.own.belly), left, own.length)) continue;
      on = there, nearest = far;
    }
    if (!on) continue;
    const Vec3 to = hand.led + at_most((*on - hand.led) - s.step, kFastest * 1000.0f / (s.rate * 3600.0f));
    if (in_front(own.seen(to - s.own.belly), left, own.length)) led[i] = to;
  }
  return led;
}

}  // namespace pes::match
