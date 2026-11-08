#include "ml/finance.h"

#include <cmath>

namespace pes::ml {

int32_t finance_clamp(int64_t v) {
  if (v > 99999999) return 99999999;
  if (v < -99999999) return -99999999;
  return int32_t(v);
}

int32_t player_monthly_income(const FinanceTables& t, int phase, int bucket, uint32_t f13c, int32_t wage) {
  int cls = 0;
  if (phase != 0 && phase != 0x17 && phase >= 0 && size_t(phase) < t.income_class.size()) {
    cls = t.income_class[size_t(phase)];
    if (cls == 2 || cls == 3)
      if (phase > 0x16 || t.phase_flag[size_t(phase)] == 0) bucket = 2;
  }
  float k;
  if (cls == 2) k = 3.0f + float(bucket);
  else if (cls == 3) k = 6.0f + float(bucket);
  else if (cls == 4) k = 10.0f + float(bucket);
  else k = 0.0f;
  const float v = (float(int32_t(f13c * uint32_t(wage))) * (1.0f / 30000.0f) * k) / 24.0f;
  return v >= 0.0f ? int32_t(float(int32_t(v + 0.5f))) : int32_t(float(int32_t(v - 0.5f)));
}

}  // namespace pes::ml
