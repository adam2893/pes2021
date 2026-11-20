#include "ml/initial_budgets.h"

#include <algorithm>
#include <climits>
#include <functional>

// The game uses separate single-precision SSE instructions; a fused multiply-add would round differently.
#pragma STDC FP_CONTRACT OFF

namespace pes::ml {
namespace {

// CVTTSS2SI: truncation toward zero; NaN and out-of-range give INT_MIN (C++ leaves those undefined).
int32_t cvtt(float f) {
  if (!(f > -2147483904.0f && f < 2147483648.0f)) return INT_MIN;
  return static_cast<int32_t>(f);
}

// Sum of the first 16 entries with 32-bit wrap-around, as the game's PADDD loop.
uint32_t top16_sum(const std::vector<uint32_t>& v) {
  uint32_t s = 0;
  for (size_t i = 0; i < 16 && i < v.size(); ++i) s += v[i];
  return s;
}

// The clamp to +-99,999,999 and the saturating add onto a budget the function zeroed first.
int32_t store(int32_t x) {
  if (x >= 99999999) return 99999999;
  if (x <= -99999999) return -99999999;
  return x;
}

}  // namespace

InitialBudgets initial_budgets(std::vector<uint32_t> values, std::vector<uint32_t> wages, int32_t preset, uint32_t tier,
                               float level_factor) {
  uint32_t wage_sum = 0;  // all squad wages, before sorting
  for (uint32_t w : wages) wage_sum += w;
  std::sort(values.begin(), values.end(), std::greater<>());  // Sort_IntRange_Recursive (0x1415656B0), largest first
  std::sort(wages.begin(), wages.end(), std::greater<>());

  InitialBudgets b;
  int32_t base = preset;
  if (base < 1) {
    const int32_t s = static_cast<int32_t>(top16_sum(values));
    base = (s / 16) * 2;  // CDQ / AND 0xF / ADD / SAR 4: signed division toward zero
  }
  const float tf = static_cast<float>(base) * level_factor;
  int32_t transfer = cvtt(tf);
  if (transfer <= 0) transfer = 10000;
  b.transfer = store(transfer);

  const float mean = static_cast<float>(static_cast<int32_t>(top16_sum(wages))) / 16.0f;  // Finance_BudgetTopCount
  float extra;
  if (tier == 0) {
    extra = mean * level_factor;
  } else {
    const float t = static_cast<float>(static_cast<int32_t>(tier)) / 10.0f;
    float k = 1.0f - t;
    k = k + 0.5f;
    k = k * level_factor;
    extra = k * mean;
  }
  const float total = extra + static_cast<float>(static_cast<int32_t>(wage_sum));
  int32_t wage = cvtt(total);
  if (wage < static_cast<int32_t>(wage_sum)) wage = static_cast<int32_t>(wage_sum);
  b.wage = wage == 0 ? 0 : store(wage);
  return b;
}

}  // namespace pes::ml
