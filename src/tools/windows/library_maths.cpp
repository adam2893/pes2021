// How often the library's functions differ from the ports of the Windows ones, over the same inputs.
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include "math/crt_math.h"
using namespace pes;
static uint32_t s = 1; static float any(float lo, float hi) { s = s * 1664525u + 1013904223u; return lo + (hi - lo) * float(s >> 8) / 16777216.0f; }
template <class A, class B> void one(const char* n, A lib, B port, float lo, float hi, bool two = false) {
  s = 1; uint64_t h = 1469598103934665603ull; int off = 0; const int N = 4000000;
  for (int i = 0; i < N; ++i) { const float x = any(lo, hi), y = two ? any(lo, hi) : 0; const float a = lib(x, y), b = port(x, y); off += std::bit_cast<uint32_t>(a) != std::bit_cast<uint32_t>(b); h = (h ^ std::bit_cast<uint32_t>(a)) * 1099511628211ull; }
  std::printf("%-6s library %016llx  differs from the port in %d of %d\n", n, (unsigned long long)h, off, N);
}
int main() {
#define F1(f, p, lo, hi) one(#f, [](float x, float) { return std::f(x); }, [](float x, float) { return p(x); }, lo, hi)
#define F2(f, p, lo, hi) one(#f, [](float x, float y) { return std::f(x, y); }, [](float x, float y) { return p(x, y); }, lo, hi, true)
  F1(sin, math::crt_sin, -7, 7); F1(cos, math::crt_cos, -7, 7); F1(acos, math::crt_acos, -1, 1); F2(atan2, math::crt_atan2, -3, 3); F2(fmod, std::fmod, -720, 720); F2(hypot, std::hypot, -3, 3);
  one("pow", [](float x, float y) { return float(std::pow(double(x), double(y))); }, [](float x, float y) { return float(std::pow(double(x), double(y))); }, 0, 3, true);
  one("log", [](float x, float) { return float(std::log(double(x))); }, [](float x, float) { return float(std::log(double(x))); }, 0, 300);
}
