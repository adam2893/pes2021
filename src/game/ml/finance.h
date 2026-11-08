// Master League user-club finances (FINDINGS 2026-11-08 "finances"). Pure logic; the platform layer loads the
// budget block and the tables.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace pes::ml {

// Per development phase (23 rows): the income class (byte 0 of the phase rows the condition boost also reads) and
// the flag at byte 0x27 of the PlayerDev_Phases rows.
struct FinanceTables {
  std::vector<int> income_class;
  std::vector<int> phase_flag;
  bool complete() const { return income_class.size() == 23 && phase_flag.size() == 23; }
};

// One player's monthly contribution to the transfer budget (0x14153A010, read): k = 3, 6 or 10 by the phase's
// income class (2, 3, 4; otherwise 0) plus `bucket` (+0x140 >> 30, forced to 2 for classes 2 and 3 when the phase
// flag is clear or the phase is above 22); value = round(f13c * wage * (1/30000) * k / 24) in single precision.
// f13c = +0x13C >> 6 & 0xFFF, wage = +0x15C. probe 40/42/43: the squad sum equals the transfer budget's rise on
// 4 of 4 first-of-month settlements. confirmed.
int32_t player_monthly_income(const FinanceTables& t, int phase, int bucket, uint32_t f13c, int32_t wage);

// Clamp of the finance adders (+-99999999).
int32_t finance_clamp(int64_t v);

}  // namespace pes::ml
