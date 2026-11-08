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

// Finance_PrizeForStage's walk (0x141566F10) over the stage codes up to `stage`: each code that the regulation has counts
// one prize-list step; code 2 (third place) counts only with +0x304 bit 9 and otherwise jumps to 4, codes 5, 6 and 0x29
// count when the team-count field (+0x308 & 0x7F0000) exceeds 0x80000 / 0x100000 / 0x200000, code 9 is skipped, and for
// regulation types 1, 2, 5 and 6 codes up to 0xC jump straight to 0xC (the league positions 0xD.. then count one each).
// 0 for stage 0x2A / 0x2B (no stage) or a list that is too short. confirmed on the stages seen (0, 1, league 13 and 14).
int32_t prize_for_stage(const std::vector<int>& list, int reg_type, uint32_t w304, uint32_t w308, int stage);

// Finance_UserGateReceipts' gate (0x14133DFC0 -> Finance_Helper_68BB0 0x141568BB0 -> FUN_141565E00): trunc(mult x
// attendance x 0.12); mult 2 for a league-type regulation (guess: FUN_141547350 -> FUN_1414CF750 taken as type 1) or by
// kind (+0x80): 1, 6, 7, 0x5B -> 2; 2, 4, 8 -> 5; 3, 5, 0x30 -> 4; otherwise 1. probe 43: kind 9 league 2 x 6365; CL kind 2 5 x 6365.
int32_t gate_base(int attendance_sum, bool league_type, int kind);

// Finance_AddToItem (0x141568950): the share of the gate booked in item 0. outcome: 0 the user won, 1 lost, 2 drew,
// 3 no result (FUN_1414E19B0 on the match's goal bytes). Share 0.05; a win with both clubs in the ranking table gives
// 0.2 when the opponent's rank byte is above the user's and 0.1 otherwise; a draw gives 0.1 when the user's rank byte is
// below the opponent's; x1.5 for a derby. rounded half away from zero. probe 43 (wins, 1273), probe 38 / 42 (CL draw
// 1591, win 3182), probe 40 (unranked ICC clubs, 318). confirmed on those four; the derby factor is read only.
int32_t gate_receipt(int32_t gate, int outcome, bool both_ranked, int user_rank, int opp_rank, bool derby);

// The popularity counter (EditData +0x1798B80, ML_DayStep_Outer 0x141300D72 via FUN_14150E950): a base by the club's
// ranking byte (10000; 15000, 20000, 25000, 35000, 50000, 65000, 80000, 110000, 140000 for 1..9) plus the sum of the
// 11 best +0x13C factors of the squad (fewer when the squad is smaller) x 32 / 11, integer division. probe 38 to 44: 123 of 123 dumps exact.
uint32_t fan_counter(bool has_rank, int rank_byte, std::vector<uint32_t> f13c);

// Clamp of the finance adders (+-99999999).
int32_t finance_clamp(int64_t v);

}  // namespace pes::ml
