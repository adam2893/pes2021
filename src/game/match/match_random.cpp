#include "match/match_random.h"

#include <algorithm>
#include <array>
#include <cmath>

#include "math/angle.h"

#pragma STDC FP_CONTRACT OFF

namespace pes::match {

namespace {
constexpr int kLogSteps = 512;

// 4096 ln(i / 512) in whole numbers. The entry for 0 stands for a tenth of a step.
const std::array<float, kLogSteps + 1>& logarithms() {
  static const auto table = [] {
    std::array<float, kLogSteps + 1> t{};
    for (int i = 0; i <= kLogSteps; ++i)
      t[static_cast<size_t>(i)] = static_cast<float>(std::round(4096.0 * std::log((i == 0 ? 0.1 : i) / kLogSteps)));
    return t;
  }();
  return table;
}

float thousandths(uint32_t v) { return static_cast<float>(v % 1000 + 1) / 1000.0f; }
}  // namespace

uint32_t MatchRandom::next() { return state = (state * 0xD2DD4D1Du + 0x4513u) & 0x7FFFFFFFu; }

int32_t MatchRandom::below(int32_t limit) {
  const auto v = static_cast<int32_t>(static_cast<float>(next()) * 0x1p-31f * 32768.0f);
  return std::min(v, 32767) % (limit != 0 ? limit : 1);
}

int32_t MatchRandom::share_of(int32_t limit) {
  if (limit <= 0) return 0;
  return std::min(static_cast<int32_t>(static_cast<float>(next()) * 0x1p-31f * static_cast<float>(limit)), limit - 1);
}

int32_t MatchRandom::either_way(int32_t limit) {
  const bool negative = below(100) >= 50;
  const int32_t v = below(limit);
  return negative ? -v : v;
}

bool MatchRandom::chance(int32_t percent) { return below(100) < percent; }

int32_t MatchRandom::bell(float width, float middle) {
  const float centre = middle + 1.0f;
  for (;;) {
    const uint32_t first = next(), second = next();
    const float place = thousandths(first) * 512.0f, angle = thousandths(second) * 360.0f;
    const int i = static_cast<int>(place);
    float log = 0.0f;
    if (i != kLogSteps) {
      const float low = logarithms()[static_cast<size_t>(i)], high = logarithms()[static_cast<size_t>(i) + 1];
      log = (high - low) * (place - static_cast<float>(i)) + low;
    }
    const float radius = std::sqrt(log * (1.0f / 4096.0f) * -2.0f) * width / 3.53223f;
    for (const float turned : {angle + 90.0f, angle}) {
      const float v = (centre + math::table_sine(turned, 1.0f) * radius) * 50.0f;
      const auto whole = static_cast<int32_t>((0.0f > v ? -1.0f : 1.0f) * 0.5f + v);
      if (whole >= 0 && whole <= 99) return whole;
    }
  }
}

}  // namespace pes::match
