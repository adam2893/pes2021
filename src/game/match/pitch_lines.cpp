#include "match/pitch_lines.h"

#include <algorithm>
#include <cmath>

namespace pes::match {

std::optional<Vec3> crossing(const Vec3& a, const Vec3& a_end, const Vec3& b, const Vec3& b_end) {
  const Vec3 u = a_end - a, v = b_end - b, w = b - a;
  const float across = u.x * v.z - u.z * v.x;
  if (std::fabs(across) < 1.1920929e-07f) return std::nullopt;
  const float s = (w.x * v.z - w.z * v.x) / across, t = (w.x * u.z - w.z * u.x) / across;
  if (s < 0.0f || s > 1.0f || t < 0.0f || t > 1.0f) return std::nullopt;
  return Vec3{a.x + s * u.x, 0.0f, a.z + s * u.z};
}

std::optional<Vec3> ways_cross(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
  const auto beside = [&](const Vec3& v) { return (v.z - a.z) * (a.x - b.x) + (a.x - v.x) * (a.z - b.z); };
  const auto across = [&](const Vec3& v) { return (c.x - v.x) * (c.z - d.z) + (v.z - c.z) * (c.x - d.x); };
  if (!(beside(d) * beside(c) < 0.0f && across(b) * across(a) < 0.0f)) return {};
  const float x = b.x - a.x, z = b.z - a.z, other_x = d.x - c.x, other_z = d.z - c.z, by = x * other_z - other_x * z;
  if (!(std::fabs(by) >= 0.00000011920929f)) return {};
  const float share = (other_z * (c.x - a.x) - other_x * (c.z - a.z)) / by;
  return Vec3{x * share + a.x, (b.y - a.y) * share + a.y, z * share + a.z};
}

std::optional<std::pair<float, float>> circle_crossings(const Vec3& a, const Vec3& b, const Vec3& centre, float radius) {
  const float squared = square(a.z - b.z) + square(a.x - b.x);
  if (squared == 0.0f) return {};
  const Vec3 from = a - centre;
  const float along = ((b.y - a.y) * from.y + (b.x - a.x) * from.x) + (b.z - a.z) * from.z;
  const float inside = along * along - (((from.y * from.y + from.x * from.x) + from.z * from.z) - radius * radius) * squared;
  if (std::fabs(inside) < 0.00000011920929f) return std::pair{-(along / squared), -(along / squared)};
  if (inside <= 0.0f) return {};
  const float root = std::sqrt(inside);
  return std::pair{(-along - root) / squared, (root - along) / squared};
}

std::optional<Vec3> foot_on(const Vec3& a, const Vec3& b, const Vec3& place) {
  const Vec3 line = b - a;
  const float squared = line.z * line.z + line.x * line.x;
  if (0.00000011920929f > squared) return {};
  const float share = ((line.x * place.x + place.y * 0.0f + line.z * place.z) - (line.x * a.x + 0.0f + line.z * a.z)) / squared;
  if (0.0f > share || share > 1.0f) return {};
  return Vec3{line.x * share + a.x, std::max(line.y * share + a.y, 0.0f), line.z * share + a.z};
}

bool in_lane(const Vec3& place, const Vec3& from, float way, float half_width, float length, float back) {
  const Vec3 at = math::turned(place - from, -way);
  return at.x > -half_width && at.x < half_width && at.z > -back && at.z < length;
}

int32_t behind_goal_line(int32_t before, const Vec3& at, const PitchMeasures& pitch) {
  constexpr float kMargin = 1.0f;
  const float x = std::fabs(at.x), z = std::fabs(at.z), half = pitch.goal.half_width, back = pitch.net_back_at_ground;
  if (pitch.goal.line > x) return 0;
  if (before == 0) return half <= z ? 2 : 1;
  if (before == 1) return x > back + kMargin || z > half + kMargin ? 2 : 1;
  return back - kMargin > x && half - kMargin > z ? 1 : 2;
}

int strip_of(const PitchMeasures& pitch, float z) {
  float edge = pitch.half_width, nearest = 200.0f;
  int strip = 0;
  for (int k = 0; k < kStrips; ++k) {
    edge = edge - 2.0f;
    const float apart = std::fabs(z - edge);
    if (nearest <= apart) break;
    strip = k, nearest = apart;
  }
  return strip;
}

}  // namespace pes::match
