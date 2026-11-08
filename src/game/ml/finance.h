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

// One squad player's share of the per-step income that accrues in pending item 1 (FUN_14133D5A0, read): the club's
// popularity counter (EditData +0x1798B80, `fans`) times max(1, f13c + 1), over 4,000,000, times (level + 1) / 3
// (`level` = byte 0x1789487), truncated. The factors the function takes from FUN_1408B5D10 (constant 1.0) and from
// the 2.0 / 0.5 match-side term (only for the club's star player or the named side) are 1.0 here.
int32_t player_step_income(uint32_t fans, uint32_t f13c, int level);

// Item 1's step gain: FUN_1415672B0, round-half-away(total * 0.05).
int32_t step_income_to_item(int32_t total);

// Share of a stage prize the club is paid (Finance_PrizePayoutValue 0x1415670E0, disassembled): prize x ratio x
// max(0.25, rank_byte / 10) x (level + 1) / 3, rounded half away from zero, where ratio = (rank_byte + 20) x 3 / rating
// (Finance_ClubPopularityRatio 0x141567E40; 1.0 and 0.25 for a club without a ranking entry) and rating = Team_GetRatingValue
// type 6 of the user team. probe 43/44: 18000 (20000, rating 87), 9000 (10000), 31142 (35000, rating 88), 4449 (5000, 88);
// the CL final 82000 = this on 80000 (72000) + the match bonus on 20000. confirmed for the cups, not for league titles.
int32_t prize_payout(int32_t prize, bool has_rank, int rank_byte, int rating, int level);

// Per-match bonus (FUN_1415671E0 0x1415671E0): amount x ratio x 0.5 x (level + 1) / 3, same rounding. The amounts come
// from the table at 0x14298A290 ({reg, stage code, amount}, 37 rows; CL final 20000, CL group stage 1500, ...), read by
// FUN_141567540. probe 43 16 Sep: 1500 -> 750 (CL group, away loss). confirmed (1 case plus the final's 10000).
int32_t match_bonus(int32_t amount, bool has_rank, int rank_byte, int rating, int level);

// Clamp of the finance adders (+-99999999).
int32_t finance_clamp(int64_t v);

}  // namespace pes::ml
