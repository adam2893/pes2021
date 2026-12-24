#include "math/angle.h"

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>

namespace pes::math {
namespace {

constexpr int kSteps = 512;
constexpr float kPi = 0x1.921fb6p+1F, kHalfPi = 0x1.921fb6p+0F;

// The original's table is the sine rounded to six decimals. No entry lies near a rounding limit, so any host library gives the same one.
const std::array<float, kSteps + 1>& sine_table() {
  static const std::array<float, kSteps + 1> table = [] {
    std::array<float, kSteps + 1> t{};
    for (int i = 0; i <= kSteps; ++i) t[i] = static_cast<float>(std::round(std::sin(i * 0x1.921fb54442d18p+1 / (2 * kSteps)) * 1e6) / 1e6);
    return t;
  }();
  return table;
}

// Two terms of the series around 0, 1, 1.5 or infinity.
float rough_atan(float v) {
  constexpr float third = 0x1.555556p-2F;
  const uint32_t size = std::bit_cast<uint32_t>(v) & 0x7fffffff;
  if (size < 0x3ee00000) return v - v * v * third * v;  // below 0.4375
  const float a = std::fabs(v);
  float base = kHalfPi, r = -1.0F / a;
  if (size < 0x3f980000) base = 0x1.921fb6p-1F, r = (a - 1.0F) / (a + 1.0F);                       // below 1.1875
  else if (size < 0x401c0000) base = 0x1.f730bep-1F, r = (a - 1.5F) / (a * 1.5F + 1.0F);          // below 2.4375
  const float angle = base - (r * r * third * r - r);
  return std::signbit(v) ? -angle : angle;
}

}  // namespace

float table_sine(float degrees, float amplitude) {
  float a = degrees;
  if (a <= 0.0F) a += 360.0F;
  else if (a >= 360.0F) a += -360.0F;
  float sign = 1.0F;
  if (a >= 180.0F) sign = -1.0F, a += -180.0F;
  if (a >= 90.0F) a = 180.0F - a;
  const float scale = sign * amplitude, position = a / 90.0F * kSteps;
  // Written so that NaN takes the early return: the original converts it to an integer outside the table.
  if (!(position > -1.0F && position < kSteps)) return scale;
  const int index = static_cast<int>(position);
  const float part = position - static_cast<float>(index);
  const auto& table = sine_table();
  return ((1.0F - part) * table[index] + part * table[index + 1]) * scale;
}

float rough_atan2(float y, float x) {
  if (x == 0.0F) return y > 0.0F ? kHalfPi : -kHalfPi;
  const float angle = rough_atan(y / x);
  if (x < 0.0F) return y < 0.0F ? angle - kPi : angle + kPi;
  return angle;
}

float direction_degrees(const Vec3& v) {
  if (v.z == 0.0F && v.x == 0.0F) return 0.0F;
  float turns = rough_atan2(v.x, v.z);
  if (turns < 0.0F) turns += 2 * kPi;
  const float degrees = turns * 57.295776F;
  if (degrees < 0.0F) return degrees + 360.0F;
  return degrees >= 360.0F ? degrees - 360.0F : degrees;
}

Vec3 turned(const Vec3& v, float degrees) {
  const float cos = table_sine(degrees + 90.0f, 1.0f), sin = table_sine(degrees, 1.0f);
  return {sin * v.z + cos * v.x, v.y, cos * v.z - sin * v.x};
}

Quaternion rotation_between(const Vec3& from, const Vec3& to) {
  const Vec3 a = unit(from), b = unit(to);
  const float half = ((b.x * a.x + b.y * a.y) + b.z * a.z) + 1.0f, sum = half + half;
  if (sum >= 0.00001f) {
    const float n = std::sqrt(sum);
    return {(b.z * a.y - b.y * a.z) / n, (b.x * a.z - b.z * a.x) / n, (b.y * a.x - b.x * a.y) / n, n * 0.5f};
  }
  // Opposite directions: half a turn about any axis across them, found from a quarter turn of `a` about x or, when that is nearly `a`, about y.
  const float zero = table_sine(180.0f, 1.0f), one = table_sine(90.0f, 1.0f);
  Vec3 c{a.x, zero * a.y - one * a.z, zero * a.z + one * a.y};
  if (!(((c.y * c.y + c.x * c.x) + c.z * c.z) * 0.9f > std::fabs((c.x * a.x + c.y * a.y) + c.z * a.z)))
    c = {a.z * one + a.x * zero, a.y, a.z * zero - a.x * one};
  const float along = (c.x * a.x + c.y * a.y) + c.z * a.z;
  const Vec3 d{c.x - a.x * along, c.y - along * a.y, c.z - a.z * along};
  const float n = std::sqrt((d.y * d.y + d.x * d.x) + d.z * d.z);
  const Vec3 axis = n != 0.0f ? Vec3{d.x / n, d.y / n, d.z / n} : d;
  return {axis.x, axis.y, axis.z, -4.37113883e-08f};  // the game's sine and cosine of a right angle: 1 and this
}

}  // namespace pes::math
