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

namespace pes::ml {

int32_t player_step_income(uint32_t fans, uint32_t f13c, int level) {
  float a = float(f13c) + 1.0f;
  if (a <= 1.0f) a = 1.0f;
  a = float(fans) * a;
  const float lv = (float(level) + 1.0f) / 3.0f;
  return int32_t(((a * 1.0f) / 4000000.0f) * lv);
}

int32_t step_income_to_item(int32_t total) {
  const float v = float(total) * 0.05f;
  return v < 0.0f ? int32_t(float(int32_t(v - 0.5f))) : int32_t(float(int32_t(v + 0.5f)));
}

}  // namespace pes::ml

namespace pes::ml {
namespace {
float ratio_of(bool has_rank, int rank_byte, int rating) {
  return has_rank ? float((rank_byte + 20) * 3) / float(rating) : 1.0f;
}
int32_t round_away(float v) {
  v = v >= 0.0f ? v + 0.5f : v - 0.5f;
  return int32_t(float(int32_t(v)));
}
}  // namespace

int32_t prize_payout(int32_t prize, bool has_rank, int rank_byte, int rating, int level) {
  float share = 0.25f;
  if (has_rank) {
    const float x = float(rank_byte) * 0.1f;
    if (x - share >= 0.0f) share = x;
  }
  const float lv = (float(level) + 1.0f) / 3.0f;
  return round_away(ratio_of(has_rank, rank_byte, rating) * float(prize) * share * lv);
}

int32_t match_bonus(int32_t amount, bool has_rank, int rank_byte, int rating, int level) {
  const float lv = (float(level) + 1.0f) / 3.0f;
  return round_away(ratio_of(has_rank, rank_byte, rating) * float(amount) * 0.5f * lv);
}

}  // namespace pes::ml
