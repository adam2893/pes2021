// Points and rotations of the body clips.
#pragma once

namespace pes::anim {

struct Point {
  float x = 0, y = 0, z = 0;
  bool operator==(const Point&) const = default;
};
struct Rotation {  // quaternion
  float x = 0, y = 0, z = 0, w = 1;
};

inline Point sum(const Point& a, const Point& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Rotation inverse(const Rotation& r) { return {-r.x, -r.y, -r.z, r.w}; }

inline Point turned(const Rotation& r, const Point& p) {
  const Point t{2 * (r.y * p.z - r.z * p.y), 2 * (r.z * p.x - r.x * p.z), 2 * (r.x * p.y - r.y * p.x)};
  return {p.x + r.w * t.x + r.y * t.z - r.z * t.y, p.y + r.w * t.y + r.z * t.x - r.x * t.z, p.z + r.w * t.z + r.x * t.y - r.y * t.x};
}

// First b, then a.
inline Rotation after(const Rotation& a, const Rotation& b) {
  return {a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y, a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w,
          a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z};
}

}  // namespace pes::anim
