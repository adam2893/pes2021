#include "match/kick_motion.h"

#include <algorithm>
#include <cmath>

#include "math/angle.h"
#include "math/crt_math.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
// Speed class, rise class, technique, contact group.
constexpr KickType kTypes[kKickTypes + 1] = {
    {15, 5, 13, 4}, {2, 0, 0, 3}, {0, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3},  // 0
    {2, 0, 0, 3}, {1, 0, 1, 3}, {2, 0, 0, 3}, {1, 0, 1, 3}, {0, 0, 0, 3}, {0, 0, 0, 3}, {0, 0, 0, 3}, {1, 0, 0, 3}, {1, 0, 0, 3}, {1, 0, 0, 3},  // 10
    {1, 0, 1, 3}, {1, 0, 1, 3}, {1, 2, 0, 3}, {3, 0, 0, 3}, {3, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {2, 0, 0, 3}, {6, 0, 2, 2}, {6, 0, 2, 2},  // 20
    {6, 0, 2, 2}, {5, 0, 2, 2}, {6, 0, 2, 2}, {8, 0, 12, 1}, {8, 0, 2, 1}, {8, 0, 12, 1}, {8, 1, 2, 1}, {8, 1, 2, 1}, {8, 1, 2, 1}, {7, 0, 3, 2},  // 30
    {7, 0, 3, 2}, {7, 0, 3, 2}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1},  // 40
    {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {9, 0, 3, 1}, {12, 0, 3, 0}, {12, 0, 3, 0}, {12, 0, 3, 0},  // 50
    {12, 0, 3, 0}, {12, 0, 3, 0}, {12, 0, 3, 0}, {12, 0, 3, 0}, {12, 0, 3, 0}, {4, 0, 4, 2}, {6, 0, 4, 2}, {9, 0, 6, 2}, {9, 0, 5, 2}, {6, 0, 4, 2},  // 60
    {6, 0, 4, 2}, {4, 0, 4, 2}, {4, 0, 4, 2}, {5, 0, 4, 2}, {7, 4, 4, 2}, {10, 0, 9, 1}, {10, 0, 9, 1}, {13, 0, 9, 0}, {13, 0, 9, 0}, {13, 0, 9, 0},  // 70
    {13, 0, 9, 0}, {8, 0, 9, 1}, {13, 0, 10, 0}, {10, 0, 8, 1}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0},  // 80
    {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {7, 0, 3, 2}, {9, 0, 3, 1}, {8, 0, 9, 1},  // 90
    {7, 4, 3, 2}, {5, 4, 3, 2}, {9, 0, 3, 1}, {8, 4, 9, 2}, {8, 0, 9, 1}, {6, 4, 4, 2}, {8, 1, 9, 1}, {10, 1, 12, 0}, {10, 1, 9, 1}, {9, 0, 3, 1},  // 100
    {7, 0, 3, 2}, {14, 0, 8, 0}, {14, 0, 8, 0}, {14, 0, 8, 0}, {12, 0, 3, 0}, {12, 0, 3, 0}, {8, 0, 11, 1}, {9, 0, 11, 1}, {13, 0, 9, 0}, {9, 0, 3, 0},  // 110
    {10, 0, 8, 0}, {9, 0, 7, 2}, {5, 0, 4, 2}, {12, 0, 4, 0}, {8, 0, 3, 2}, {8, 0, 3, 2}, {8, 0, 12, 1}, {13, 0, 7, 1}, {13, 0, 7, 1}, {9, 0, 3, 1},  // 120
    {13, 0, 10, 0}, {13, 0, 10, 0}, {12, 3, 5, 0}, {12, 3, 5, 0}, {14, 4, 10, 0}, {3, 0, 8, 0}, {14, 0, 8, 0}, {9, 0, 7, 2}, {10, 0, 3, 1}, {12, 0, 3, 1},  // 130
    {13, 0, 3, 0}, {13, 0, 3, 0}, {14, 0, 8, 0}, {9, 0, 3, 1}, {9, 0, 3, 1}, {10, 0, 9, 1}, {12, 0, 3, 0}, {12, 0, 3, 0}, {13, 0, 10, 0}, {2, 0, 0, 3},  // 140
    {15, 5, 13, 4},  // 150
};

// The last row belongs to type 150, the end mark of the types: the original has no row for it and reads what follows its table.
constexpr RiseLimits kRise[] = {{-60.0f, 60.0f}, {10.0f, 60.0f}, {30.0f, 85.0f}, {35.0f, 85.0f}, {3.0f, 60.0f}, {0x747p-149f, 0x748p-149f}};

int8_t header_zone(float angle, float ball_from) {
  if (std::fabs(angle) < 30.0f) return 9;
  const float across = math::turn(math::wrapped_degrees(ball_from), math::wrapped_degrees(angle));
  const int8_t right = angle < 30.0f ? 9 : angle < 157.5f ? 13 : 17;
  if (ball_from <= 0.0f) {
    if (across > 0.0f) return right;
    if (angle < -157.5f) return 0;
    if (angle < -30.5f) return 4;
    return angle < 30.0f ? 9 : angle < 112.5f ? 13 : 17;
  }
  if (across < 0.0f) return angle < -157.5f ? 0 : angle < -30.5f ? 4 : 9;
  if (angle < -112.5f) return 0;
  return angle < -30.5f ? 4 : right;
}
}  // namespace

const KickType& kick_type(int type) { return kTypes[type >= 1 && type <= kKickTypes ? type : 42]; }

KickMotion or_default(const KickMotion& motion, int32_t action) {
  if (motion.type != -1) return motion;
  KickMotion m{.type = 39, .height_step = 0, .zone = 11, .swing = 1};
  if (action == kCornerPass) m.type = 42;
  if (action == kGoalKick) m.type = 28;
  if (action == kPunt) m.type = 65, m.height_step = 2;
  return m;
}

int8_t kick_zone(float angle, int type, float ball_from) {
  switch (type) {
    case 7: case 8: case 9: case 12: case 13: case 24: case 27: return header_zone(angle, ball_from);
    default: break;
  }
  if (kick_type(type).technique <= 1) return angle < -157.5f ? 0 : angle < -30.5f ? 4 : angle < 30.0f ? 9 : angle < 157.5f ? 13 : 17;
  constexpr struct {
    float below;
    int8_t zone;
  } kZones[] = {{-157.5f, 0}, {-112.5f, 2}, {-67.5f, 4}, {-22.5f, 6}, {22.5f, 9}, {67.5f, 11}, {112.5f, 13}, {157.5f, 15}};
  for (const auto& z : kZones)
    if (angle < z.below) return z.zone;
  return 17;
}

RiseLimits rise_limits(const Kicker& k, const BallPath& path, const BallWorld& world) {
  const KickMotion m = or_default(k.motion, k.action);
  const KickType& type = kick_type(m.type);
  RiseLimits r = kRise[type.rise_class];
  if (type.rise_class == 3 && (m.zone == 0 || m.zone == 2 || m.zone == 15 || m.zone == 17)) r.least = m.swing == 1 ? 70.0f : 50.0f;
  if (type.technique == 0) {
    if (m.type == 4 || m.type == 16 || m.type == 19) r.least = std::fmax(r.least, 30.0f);
  } else if (type.technique == 8 && m.height_step <= 1) {
    r.most = std::fmin(r.most, 20.0f);
  }
  if (m.type == 81) r = {std::fmax(r.least, 15.0f), std::fmax(r.most, 30.0f)};
  if (m.type == 127) r.most = std::fmin(r.most, 15.0f);
  if (m.type == 131) r.most = std::fmin(r.most, 25.0f);

  // Single animations with limits of their own.
  switch (k.clip) {
    case 2100: case 2109: case 2119: case 2126: case 2129: case 2130: case 2131: case 2132: case 2138: case 2143: case 2145: case 2146:
    case 2153: case 2154: case 2164: case 2165: case 2168: case 2170: case 2171: case 2172: case 2176: case 2179: case 2180: case 2187:
    case 2188: r.least = std::fmax(r.least, 0.0f); break;
    case 2113: {
      const float turned = math::turn(math::wrapped_degrees(k.run_direction), k.facing_at_kick);
      if (k.with_left ? turned < -22.5f : turned > 22.5f) r.least = std::fmax(r.least, 15.0f);
      break;
    }
    case 2173: {
      const Vec3 way = path.step(0, world.steps_per_second);
      if (way.y > 0.0f) {
        r.least = std::fmax(r.least, math::crt_atan2(way.y, std::sqrt(way.z * way.z + way.x * way.x)) * 57.295776f - 15.0f);
        r.most = r.most <= 80.0f ? std::fmax(r.least + 30.0f, r.most) : 80.0f;
      }
      break;
    }
    case 2428: r.least = std::fmax(r.least, 45.0f); break;
    case 2592: case 2594: r.most = 0.0f; break;
    case 2696: case 2757: r.least = std::fmax(r.least, 30.0f); break;
    default: break;
  }
  return r;
}

}  // namespace pes::match
