// Vector and rotation values of the match. Axes: y is up, x and z span the pitch; metres, seconds, radians per second.
// Only what every module computes the same way. The order of a sum decides the last bit: these follow the original's own helpers.
#pragma once
#include <cmath>

namespace pes::math {

struct Vec3 {
  float x = 0, y = 0, z = 0;
};
struct Quaternion {
  float x = 0, y = 0, z = 0, w = 1;
};

constexpr Vec3 operator+(const Vec3& a, const Vec3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
constexpr Vec3 operator-(const Vec3& a, const Vec3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
constexpr Vec3 operator*(float s, const Vec3& v) { return {s * v.x, s * v.y, s * v.z}; }

inline float length(const Vec3& v) { return std::sqrt((v.x * v.x + v.y * v.y) + v.z * v.z); }

// The direction of v; v itself when it is 0.
inline Vec3 unit(const Vec3& v) {
  const float n = length(v);
  return n != 0.0f ? Vec3{v.x / n, v.y / n, v.z / n} : v;
}

// The rotation b followed by a.
constexpr Quaternion multiply(const Quaternion& a, const Quaternion& b) {
  return {((a.y * b.z - a.z * b.y) + b.x * a.w) + a.x * b.w, ((b.x * a.z - a.x * b.z) + a.w * b.y) + b.w * a.y,
          ((a.x * b.y - b.x * a.y) + a.w * b.z) + b.w * a.z, ((b.w * a.w - a.x * b.x) - b.y * a.y) - a.z * b.z};
}

constexpr Vec3 rotate(const Quaternion& q, const Vec3& v) {
  const Quaternion r = multiply(multiply(q, {v.x, v.y, v.z, 0.0f}), {-q.x, -q.y, -q.z, q.w});
  return {r.x, r.y, r.z};
}

}  // namespace pes::math
