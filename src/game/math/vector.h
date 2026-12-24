// Vector and rotation values of the match. Axes: y is up, x and z span the pitch; metres, seconds, radians per second.
// Only what every module computes the same way. A sum of three products is written out where it is used: its order decides the last bit.
#pragma once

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

}  // namespace pes::math
