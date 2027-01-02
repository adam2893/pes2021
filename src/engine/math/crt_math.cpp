#include "math/crt_math.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <utility>

#include "math/crt_math_tables.h"

namespace pes::math {
namespace {

constexpr uint32_t kSign = 0x80000000, kInfinity = 0x7f800000, kQuiet = 0x00400000, kInvalid = 0xffc00000;
constexpr double kHalfPi = 0x1.921fb54442d18p+0, kPi = 0x1.921fb54442d18p+1, kQuarterPi = 0x1.921fb54442d18p-1;

uint32_t bits(float x) { return std::bit_cast<uint32_t>(x); }
uint64_t bits(double x) { return std::bit_cast<uint64_t>(x); }
float from(uint32_t b) { return std::bit_cast<float>(b); }
double from(uint64_t b) { return std::bit_cast<double>(b); }
uint32_t exponent(double x) { return static_cast<uint32_t>(bits(x) >> 52) & 0x7ff; }
float quiet(float nan) { return from(bits(nan) | kQuiet); }

struct Reduced {
  double r;         // the angle minus the nearest multiple of pi/2
  uint32_t region;  // that multiple; only the low two bits count
};

struct Product {
  uint64_t low, high;
};
Product multiply(uint64_t a, uint64_t b) {
  const uint64_t al = a & 0xffffffff, ah = a >> 32, bl = b & 0xffffffff, bh = b >> 32;
  const uint64_t ll = al * bl, lh = al * bh, hl = ah * bl, middle = (ll >> 32) + (lh & 0xffffffff) + (hl & 0xffffffff);
  return {(middle << 32) | (ll & 0xffffffff), ah * bh + (lh >> 32) + (hl >> 32) + (middle >> 32)};
}

// Large angles: multiply by a 192-bit window of 2/pi and keep the fraction.
Reduced reduce_large(double magnitude) {
  const int e = static_cast<int>(bits(magnitude) >> 52) - 1023;
  const uint64_t mantissa = (bits(magnitude) & 0xfffffffffffff) | (1ull << 52);
  const auto window = [first = 134 - (e >> 3)](int word) {
    uint64_t v = 0;
    for (int i = 7; i >= 0; --i) v = v << 8 | tables::kTwoOverPi[first + 8 * word + i];
    return v;
  };
  const Product p0 = multiply(window(0), mantissa), p1 = multiply(window(1), mantissa), p2 = multiply(window(2), mantissa);
  uint64_t w0 = p0.low, w1 = p1.low + p0.high;
  uint64_t w2 = p1.high + (w1 < p0.high) + p2.low;
  const int fraction = 54 - (e & 7);
  const bool round_up = (w2 >> (fraction - 1)) & 1;
  const uint32_t region = static_cast<uint32_t>((w2 >> fraction) + round_up) & 3;
  uint64_t sign = 0;
  if (round_up) {
    w0 = ~w0, w1 = ~w1, w2 = ~w2;
    sign = 1ull << 63;
  }
  const int drop = (e & 7) + 10;
  w2 = w2 << drop >> drop;
  int power = drop - 64;
  if (w2 == 0) w2 = w1, w1 = w0, power -= 64;
  const int top = 63 - std::countl_zero(w2);
  power += top;
  if (top < 52) w2 = w2 << (52 - top) | w1 >> (12 + top);
  else w2 >>= top - 52;
  w2 = (w2 & ~(1ull << 52)) | sign | static_cast<uint64_t>(power + 1023) << 52;
  return {from(w2) * kHalfPi, region};
}

constexpr double kTwoByPi = 0x1.45f306dc9c883p-1, kHalfPi1 = 0x1.921fb544p+0, kHalfPi1Tail = 0x1.0b4611a626331p-34;
constexpr double kHalfPi2 = 0x1.0b4611a6p-34, kHalfPi2Tail = 0x1.3198a2e037073p-69;

double sin_series(double x) {
  const double x2 = x * x, x4 = x2 * x2, x3 = x * x2;
  const double high = (0x1.71de3a556c734p-19 * x2 + -0x1.a01a01a01a01ap-13) * x4, low = 0x1.1111111111111p-7 * x2 + -0x1.5555555555555p-3;
  return x + (high + low) * x3;
}
double cos_series(double x) {
  const double x2 = x * x, x4 = x2 * x2;
  const double high = (-0x1.27e4fb7789f5cp-22 * x2 + 0x1.a01a01a01a019p-16) * x4, low = -0x1.6c16c16c16c16p-10 * x2 + 0x1.5555555555555p-5;
  return (-0.5 * x2 + 1.0) + (high + low) * x4;
}

// Sine (odd = 0) or cosine (odd = 1) of an angle above pi/4, without its sign.
double sin_or_cos(double magnitude, uint32_t cosine, uint32_t& region) {
  if (magnitude >= (cosine ? 500000.0 : 16000000.0)) {  // the two functions switch at different sizes
    const Reduced large = reduce_large(magnitude);
    region = large.region;
    return (region ^ cosine) & 1 ? cos_series(large.r) : sin_series(large.r);
  }
  const int multiple = static_cast<int>(magnitude * kTwoByPi + 0.5);
  region = static_cast<uint32_t>(multiple);
  const double n = multiple;
  double head = magnitude - kHalfPi1 * n, r = head - kHalfPi1Tail * n;
  const uint32_t size = exponent(r);
  if (static_cast<int>(exponent(magnitude) - size) > 15) {  // close to a multiple of pi/2: subtract it in two parts
    const double before = head, part = kHalfPi2 * n;
    head -= part;
    r = head - (kHalfPi2Tail * n - ((before - head) - part));
  }
  const bool use_cos = (region ^ cosine) & 1;
  if (size >= 0x3f2) return use_cos ? cos_series(r) : sin_series(r);
  if (size <= 0x3de) return use_cos ? 1.0 : r;
  return use_cos ? 1.0 - r * r * 0.5 : r - 0x1.5555555555555p-3 * r * (r * r);
}

double tan_series(double x) {
  const double x2 = x * x;
  const double numerator = -0x1.19dba6efd6aadp-6 * x2 + 0x1.8a8b0da56cb17p-2;
  const double denominator = (0x1.2e29003c692d9p-6 * x2 + -0x1.07266d7b3511bp-1) * x2 + 0x1.27e84a3e73a2ep+0;
  return x + x2 * x * (numerator / denominator);
}

// The part of arcsine and arccosine for an argument (or half-angle argument) r = y * y below 1/4.
float arc_ratio(float r) {
  return r * (0.184161606965100694821398249421F +
              (-0.0565298683201845211985026327361F + (-0.0133819288943925804214011424456F - 0.00396137437848476485201154797087F * r) * r) * r) /
         (1.10496961524520294485512696706F - 0.836411276854206731913362287293F * r);
}

// e^w times 2^0, for the shared end of exp and pow. The caller has checked the range.
double exp_core(double w) {
  const double n = std::nearbyint(w * 0x1.71547652b82fep+6);
  const double r = w - n * 0x1.62e42fefa39efp-7;
  const int k = static_cast<int>(n), index = k & 63;
  const double t = from(tables::kExp2[index]), m = r * r * (r * 0x1.5555555555555p-3 + 0.5) + r;
  return (m * t + t) * from(static_cast<uint64_t>((k >> 6) + 1023) << 52);
}

// Natural logarithm in double precision of a positive or negative float's magnitude, for pow.
double log_for_pow(double x) {
  const double f = x - 1.0;
  if (std::fabs(f) < 0.0625) {
    const double half = f / (f + 2.0), u = half + half, v = u * u, correction = half * f;
    const double low = u * v * (v * 0x1.9999999bac6d4p-7 + 0x1.55555555554e6p-4);
    const double high = v * v * (u * v) * (v * 0x1.c8034c85dfffp-12 + 0x1.2492307f1519fp-9);
    return f + ((low + high) - correction);
  }
  const uint64_t mantissa = bits(x) & 0xfffffffffffff;
  const uint32_t index = static_cast<uint32_t>(mantissa >> 44) + static_cast<uint32_t>(mantissa >> 43 & 1);
  const double nearest = from(static_cast<uint64_t>(index | 0x3fe00) << 44), y = from(mantissa | 0x3fe0000000000000);
  const double r = (nearest - y) * from(tables::kInverse[index]);
  const double series = r * r * (0x1.5555555555555p-2 * r + 0.5) + r;
  return (static_cast<int>(exponent(x)) - 1023) * 0x1.62e42fefa39efp-1 + from(tables::kLn[index]) - series;
}

enum class Parity { kFraction, kEven, kOdd };
Parity parity(float y) {
  if ((bits(y) & kInfinity) > 0x4b000000) return Parity::kEven;  // 2^24 and above
  const int whole = static_cast<int>(y);
  if (static_cast<float>(whole) != y) return Parity::kFraction;
  return whole & 1 ? Parity::kOdd : Parity::kEven;
}

}  // namespace

float crt_sin(float x) {
  const uint32_t b = bits(x), magnitude = b & ~kSign;
  if (magnitude >= kInfinity) return magnitude > kInfinity ? quiet(x) : from(kInvalid);
  const double d = x, a = std::fabs(d);
  if (a <= kQuarterPi) {
    if (a >= 0x1p-7) return static_cast<float>(sin_series(d));
    return a >= 0x1p-13 ? static_cast<float>(d - d * d * d * 0x1.5555555555555p-3) : x;
  }
  uint32_t region;
  const double s = sin_or_cos(a, 0, region);
  return static_cast<float>((region >> 1 & 1) == b >> 31 ? s : 0.0 - s);
}

float crt_cos(float x) {
  const uint32_t magnitude = bits(x) & ~kSign;
  if (magnitude >= kInfinity) return magnitude > kInfinity ? quiet(x) : from(kInvalid);
  const double a = std::fabs(static_cast<double>(x));
  if (a <= kQuarterPi) return static_cast<float>(cos_series(a));
  uint32_t region;
  const double c = sin_or_cos(a, 1, region);
  return static_cast<float>((region + 1) & 2 ? 0.0 - c : c);
}

float crt_tan(float x) {
  const uint32_t magnitude = bits(x) & ~kSign;
  if (magnitude >= kInfinity) return magnitude > kInfinity ? quiet(x) : from(kInvalid);
  const double d = x, a = std::fabs(d);
  if (a <= kQuarterPi) {
    if (a >= 0x1p-13) return static_cast<float>(tan_series(d));
    return a >= 0x1p-27 ? static_cast<float>(d * d * d * 0x1.5555555555555p-2 + d) : x;
  }
  Reduced reduced;
  if (a >= 8388608.0) {
    reduced = reduce_large(a);
  } else {
    const int multiple = static_cast<int>(kTwoByPi * a + 0.5);
    reduced = {a - multiple * kHalfPi1 - multiple * kHalfPi1Tail, static_cast<uint32_t>(multiple)};
  }
  double t = tan_series(reduced.r);
  if (reduced.region & 1) t = -1.0 / t;
  return static_cast<float>(bits(x) & kSign ? -t : t);
}

float crt_asin(float x) {
  constexpr float half_pi_tail = 7.5497894159e-08F, quarter_pi = 7.8539812565e-01F, half_pi = 1.5707963705e+00F;
  const uint32_t magnitude = bits(x) & ~kSign;
  const int e = static_cast<int>(magnitude >> 23) - 127;
  if (magnitude > kInfinity) return quiet(x);
  if (e < -14) return x;
  if (e >= 0) return x == 1.0F ? half_pi : x == -1.0F ? -half_pi : from(kInvalid);
  const float y = std::fabs(x);
  float v;
  if (e >= -1) {
    const float r = 0.5F * (1.0F - y), s = std::sqrt(r), u = arc_ratio(r), s1 = from(bits(s) & 0xffff0000);
    const float c = (r - s1 * s1) / (s + s1);
    const float p = 2.0F * s * u - (half_pi_tail - 2.0F * c), q = quarter_pi - 2.0F * s1;
    v = quarter_pi - (p - q);
  } else {
    v = y + y * arc_ratio(y * y);
  }
  return x < 0 ? -v : v;
}

float crt_acos(float x) {
  constexpr double tail = 6.12323399573676603587e-17;
  const uint32_t magnitude = bits(x) & ~kSign;
  const int e = static_cast<int>(magnitude >> 23) - 127;
  if (magnitude > kInfinity) return quiet(x);
  if (e < -26) return static_cast<float>(kHalfPi);
  if (e >= 0) return x == 1.0F ? 0.0F : x == -1.0F ? static_cast<float>(kPi) : from(kInvalid);
  if (e < -1) return static_cast<float>(kHalfPi - (x - (tail - x * arc_ratio(x * x))));
  const float r = 0.5F * (1.0F - std::fabs(x)), s = std::sqrt(r), u = arc_ratio(r);
  if (x < 0) return static_cast<float>(kPi - 2.0 * (s + (s * u - tail)));
  const float s1 = from(bits(s) & 0xffff0000), c = (r - s1 * s1) / (s + s1);
  return 2.0F * s1 + (2.0F * c + 2.0F * s * u);
}

float crt_atan(float x) {
  if ((bits(x) & ~kSign) > kInfinity) return quiet(x);
  const double v = std::fabs(static_cast<double>(x));
  double r, c;
  if (v < 7.0 / 16) r = v, c = 0.0;
  else if (v < 11.0 / 16) r = (2.0 * v - 1.0) / (2.0 + v), c = 4.63647609000806093515e-01;
  else if (v < 19.0 / 16) r = (v - 1.0) / (1.0 + v), c = kQuarterPi;
  else if (v < 39.0 / 16) r = (v - 1.5) / (1.0 + 1.5 * v), c = 9.82793723247329054082e-01;
  else r = -1.0 / v, c = kHalfPi;
  const double s = r * r;
  const double q = r * s * (0.296528598819239217902158651186e0 + (0.192324546402108583211697690500e0 + 0.470677934286149214138357545549e-2 * s) * s) /
                   (0.889585796862432286486651434570e0 + (0.111072499995399550138837673349e1 + 0.299309699959659728404442796915e0 * s) * s);
  const double z = c - (q - r);
  return static_cast<float>(bits(x) & kSign ? -z : z);
}

float crt_atan2(float y, float x) {
  const uint32_t ax = bits(x) & ~kSign, ay = bits(y) & ~kSign;
  if (ax > kInfinity) return quiet(x);
  if (ay > kInfinity) return quiet(y);
  const bool x_negative = bits(x) & kSign, y_negative = bits(y) & kSign;
  const auto signed_as_y = [&](double angle) { return static_cast<float>(y_negative ? -angle : angle); };
  if (ay == 0) return x_negative ? signed_as_y(kPi) : y;
  if (ax == 0) return signed_as_y(kHalfPi);
  const double dx = x, dy = y;
  const int apart = static_cast<int>(exponent(dy)) - static_cast<int>(exponent(dx));
  if (apart > 26) return signed_as_y(kHalfPi);
  if (apart < -13 && !x_negative) return apart < -150 ? signed_as_y(0.0) : static_cast<float>(dy / dx);
  if (apart < -26) return signed_as_y(kPi);
  if (ax == kInfinity && ay == kInfinity) return signed_as_y(x_negative ? 2.3561944901923449e+00 : kQuarterPi);
  double u = std::fabs(dx), v = std::fabs(dy);
  const bool swapped = u < v;
  if (swapped) std::swap(u, v);
  const double ratio = v / u;
  double q;
  if (ratio > 0.0625) {
    const int index = static_cast<int>(256 * ratio + 0.5);
    const double r = (256 * v - index * u) / (256 * u + index * v);
    q = from(tables::kAtan[index - 16]) + r - r * (r * r) * 0.33333333333224095522;
  } else if (ratio < 1.e-4) {
    q = ratio;
  } else {
    const double s = ratio * ratio;
    q = ratio - ratio * s * (0.33333333333333170500 - s * (0.19999999999393223405 - s * 0.14285713561807169030));
  }
  if (swapped) q = kHalfPi - q;
  if (x_negative) q = kPi - q;
  return signed_as_y(q);
}

float crt_exp(float x) {
  const uint32_t magnitude = bits(x) & ~kSign;
  if (magnitude > kInfinity) return quiet(x);
  if (magnitude == kInfinity) return bits(x) & kSign ? 0.0F : x;
  const double w = x, scaled = w * 0x1.71547652b82fep+6;
  if (scaled >= 8192.0) return from(kInfinity);
  if (scaled < -9600.0) return 0.0F;
  return static_cast<float>(exp_core(w));
}

float crt_log(float x) {
  const uint32_t b = bits(x);
  if ((b & ~kSign) > kInfinity) return quiet(x);
  if ((b & ~kSign) == 0) return from(kInfinity | kSign);
  if (b & kSign) return from(kInvalid);
  if (b == kInfinity) return x;
  if (std::fabs(x - 1.0F) < 0.0625F) {
    const float r = x - 1.0F, half = r / (2.0F + r), correction = r * half, u = half + half, v = u * u;
    return r + ((v * from(0x3c4ccccdu) + from(0x3daaaaabu)) * (u * v) - correction);
  }
  uint32_t mantissa = b & 0x7fffff;
  float power = static_cast<float>(static_cast<int>(b >> 23) - 127);
  if (b >> 23 == 0) {  // denormal
    const uint32_t normal = bits(from(mantissa | 0x3f800000u) - 1.0F);
    mantissa = normal & 0x7fffff;
    power = static_cast<float>(static_cast<int>(normal >> 23) - 253);
  }
  const uint32_t index = (mantissa >> 16) + (mantissa >> 15 & 1);
  const float r = (from(index << 16 | 0x3f000000u) - from(mantissa | 0x3f000000u)) * from(tables::kInverseFloat[index]);
  const float series = r + (r * from(0x3eaaaaabu) + 0.5F) * (r * r);
  return (from(0x3f317000u) * power + from(tables::kLnLead[index])) + ((from(0x3805fdf4u) * power - series) + from(tables::kLnTail[index]));
}

float crt_pow(float x, float y) {
  const uint32_t bx = bits(x), by = bits(y), ax = bx & ~kSign, ay = by & ~kSign;
  constexpr uint32_t one = 0x3f800000, quiet_nan = 0x7fc00000;
  const bool y_negative = by & kSign;
  if (ay > kInfinity) {
    if (ax > kInfinity) return bx == kInvalid ? quiet(y) : quiet(x);
    if (bx != one) return quiet(y);
    return ay >= quiet_nan ? 1.0F : 1.5F;  // 1 to a signalling NaN: the library sets the NaN bit in the 1 it returns
  }
  if (ay == kInfinity) {
    if (ax > kInfinity) return quiet(x);
    if (ax == one) return 1.0F;
    return (ax < one) == y_negative ? from(kInfinity) : 0.0F;
  }
  if (ay == 0) return ax > kInfinity && ax < quiet_nan ? from(ax | kQuiet) : 1.0F;
  if (ax > kInfinity) return quiet(x);
  if (by == one) return x;
  const uint32_t odd_sign = bx & kSign && parity(y) == Parity::kOdd ? kSign : 0;
  if (ax == kInfinity) return from((y_negative ? 0 : kInfinity) | odd_sign);
  if (ax == 0) return from((y_negative ? kInfinity : 0) | odd_sign);
  if (bx & kSign && parity(y) == Parity::kFraction) return from(kInvalid);
  const double w = y * log_for_pow(x);
  if (w > 0x1.62e43p+6) return from(kInfinity | odd_sign);
  if (w <= -0x1.9d1dap+6) return from(odd_sign);
  return from(bits(static_cast<float>(exp_core(w))) | odd_sign);
}

float crt_sqrt(float x) {
  if ((bits(x) & ~kSign) > kInfinity) return quiet(x);
  return x < 0 ? from(kInvalid) : std::sqrt(x);
}

float crt_fmod(float x, float y) {
  if ((bits(x) & ~kSign) > kInfinity) return quiet(x);
  if ((bits(x) & ~kSign) == kInfinity) return from(kInvalid);
  if ((bits(y) & ~kSign) > kInfinity) return quiet(y);
  return y == 0 ? from(kInvalid) : std::fmod(x, y);
}

}  // namespace pes::math
