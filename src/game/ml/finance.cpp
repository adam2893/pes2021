#include "ml/finance.h"

#include <algorithm>
#include <cmath>
#include <functional>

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

namespace pes::ml {

int32_t prize_for_stage(const std::vector<int>& list, int reg_type, uint32_t w304, uint32_t w308, int stage) {
  if (stage == 0x2A || stage == 0x2B || stage < 0) return 0;
  size_t idx = 0;
  uint32_t code = 0;
  while (true) {
    uint32_t c = code;
    if (c == uint32_t(stage)) break;
    bool count = false;
    if (c == 2) {
      if (!(w304 >> 9 & 1)) { c = 3; code = c + 1; if (code >= 0x2B) break; continue; }
      count = true;
    } else if (c == 5) {
      count = (w308 & 0x7F0000) > 0x80000;
    } else if (c == 6) {
      count = (w308 & 0x7F0000) > 0x100000;
    } else if (c != 9) {
      if (c == 0x29) {
        count = (w308 & 0x7F0000) > 0x200000;
      } else {
        const bool jump = reg_type >= 1 && (reg_type <= 2 || reg_type == 5 || reg_type == 6) && c <= 0xC;
        if (jump) c = 0xC; else count = true;
      }
    }
    if (count) ++idx;
    code = c + 1;
    if (code >= 0x2B) break;
  }
  return idx < list.size() ? int32_t(list[idx]) : 0;
}

int32_t gate_base(int attendance_sum, bool league_type, uint32_t w304, int kind) {
  int mult = 1;
  if (league_type) mult = (w304 >> 30) < 2 ? 2 : 1;
  else if (kind == 1 || kind == 6 || kind == 7 || kind == 0x5B) mult = 2;
  else if (kind == 2 || kind == 4 || kind == 8) mult = 5;
  else if (kind == 3 || kind == 5 || kind == 0x30) mult = 4;
  return int32_t(float(uint32_t(mult * attendance_sum)) * 0.12f);
}

int32_t expected_spectators(int team_rating, uint32_t capacity, bool home, uint32_t fans, bool full) {
  const uint32_t interested = full ? capacity : uint32_t(5200 * std::max(team_rating, 63) - 322400);
  const auto part = [&](float share) { return uint32_t(int64_t(float(float(interested) * share) + 0.5f)); };
  return int32_t(home ? std::min(part(0.8f) + fans / 10, 4 * capacity / 5) : std::min(part(0.2f), capacity / 5));
}

int32_t gate_receipt(int32_t gate, int outcome, bool both_ranked, int user_rank, int opp_rank, bool raised) {
  if (gate == 0) return 0;
  float f = 0.05f;
  if (outcome == 0) {
    if (both_ranked) f = opp_rank <= user_rank ? 0.1f : 0.2f;
  } else if (outcome == 2 && both_ranked && user_rank < opp_rank) {
    f = 0.1f;
  }
  return round_away(float(gate) * f * (raised ? 1.5f : 1.0f));
}

uint32_t fan_counter(bool has_rank, int rank_byte, std::vector<uint32_t> f13c) {
  static const int base[10] = {10000, 15000, 20000, 25000, 35000, 50000, 65000, 80000, 110000, 140000};
  const int b = has_rank && rank_byte >= 1 && rank_byte <= 9 ? base[rank_byte] : 10000;
  std::sort(f13c.begin(), f13c.end(), std::greater<uint32_t>());
  uint32_t sum = 0;
  const size_t n = std::min<size_t>(f13c.size(), 11);
  for (size_t i = 0; i < n; ++i) sum += f13c[i];
  return uint32_t(b) + (sum * 32u) / 11u;
}

}  // namespace pes::ml

namespace pes::ml {

int32_t season_a(int rank_pos) {
  const int32_t v = int32_t(23000000u / uint64_t(uint32_t(int32_t(rank_pos) + 10))) - 40000;
  return finance_clamp(v < 1 ? 1000 : v);
}

int32_t season_b(uint32_t fans, int rank_pos) {
  const int64_t f = std::max<int64_t>(int32_t(fans), 150000);
  const int64_t r = std::min<int64_t>(uint32_t(int32_t(rank_pos)), 400);
  const int64_t v = f * 25 - r * 670 - 3451330;
  return finance_clamp(v < 1 ? 1000 : v);
}

int32_t season_vary(int32_t v, int draw) {
  const float t = float(draw - 10) / -100.0f;
  return finance_clamp(int64_t(v) - int64_t(int32_t(t * float(v))));
}

int32_t player_value(const WageInput& in) {
  const int r = in.rating & 0xFF;
  const int base = r < 0x42 ? r * 13 : r < 0x4C ? r * 0x33C - 0xCEEF : r < 0x56 ? r * 0x87F - 0x25990 : r * 0x40F1 - 0x15176A;
  float t2 = 0.0f, t3 = 0.0f;
  if (in.team_valid) {
    t2 = (float(in.rank_byte) - 5.0f) / 20.0f;
    t3 = in.tier ? (5.0f - float(in.tier)) / 20.0f : 0.0f;
  }
  const float t1 = (float(in.f13c & 0xFFF) - 1000.0f) / 10000.0f;
  const float t4 = (float(std::min(in.f30, 7)) - 4.0f) / 20.0f;
  float s = t1;
  s += 1.0f; s += t2; s += t3; s += t4; s += in.star_terms; s += float(in.f149 & 0xFF) / 500.0f;
  const float factor = s > 100.0f ? 100.0f : std::max(0.1f, s);
  const int32_t v = int32_t(factor * float(base));
  return v > 0x5F5E09C ? 0x5F5E09C : v < 0 ? 0 : v;
}

uint32_t signing_f13c(int rating, int f30) {
  const int x = ((rating - 60) + std::min(f30, 7) * 2) * 5;
  return uint32_t(std::min(3000, std::max(0, x)));
}

}  // namespace pes::ml
