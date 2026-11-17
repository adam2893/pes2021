// Season-switch development and retirements. apply_season_development_exact is the game's rule (fidelity: exact per
// player, tests/game/season_development_test.cpp on probe 48 day 180 -> 181; game 0x1412DD510, read 2026-11-13). The
// fitted apply_season_development, retirement and regen models are fidelity: approximate (behavioural), fitted to probe 42
// (tests/behaviour/competition/development_run42_2026-11-07.txt, day 180 -> 181); the first is only the fallback for
// worlds without the exe tables.
#pragma once
#include <array>
#include "competition/league_order.h"

namespace pes::team {

constexpr int kDevAbilities = 25;  // Player_GetField order 0x0E..0x1F, 0x21..0x27

struct DevPlayer {
  int age = 16;
  int regpos = 0;  // 0 = goalkeeper
  std::array<int, kDevAbilities> ability{};
};

// The game's tables (read from the exe by the platform layer): the 25 ability ids in draw order and, per ability, 26
// coefficients by age column (per mille of an ability point; the age column is age - age_adj clamped to 14..41).
struct SeasonDevTables {
  std::array<int32_t, kDevAbilities> ids{};
  std::array<std::array<int32_t, 26>, kDevAbilities> coef{};
  bool complete() const { return ids[0] != 0; }
};

// Index of a Player_GetField ability id in DevPlayer::ability, -1 when it is none of the 25.
int dev_ability_index(int field_id);

// The game's season development of one player (ML_Player_SeasonDevelop, game 0x1412DD510). Per ability in table order
// (goalkeeper skills 0x10 and 0x1C..0x1F only when gk_skills, i.e. Player_GetField 0xD != 0): one Below(1000) draw.
// x = float(factor * coef * keep * 0.5) with factor = the player's growth word bits 0..8 (bits 9..16 when the
// coefficient is negative) / 100 and keep = 1 below 90, (110 - ability) * 0.05 from 90; whole = x / 1000 and rem = x % 1000
// (truncating), ability += whole, and one more step (toward the sign of rem) when draw <= |rem|; result 40..99.
// The caller decides who is developed (the game skips records in states 5 and 6 and the user club's players).
void apply_season_development_exact(DevPlayer& p, const SeasonDevTables& t, int age_adj, uint32_t growth_word, bool gk_skills,
                                    competition::Xorshift128& rng);

// Adds the season's deltas: each ability draws up / down / unchanged (-1/0/+1) from its per-age-band share (probe 42) and
// clamps to 40..99. Age is not advanced.
// Outfield players never change abilities 2 and 14..17 (goalkeeper skills sit at 40 in the data).
void apply_season_development(DevPlayer& p, competition::Xorshift128& rng);

// Retirement decision for a player of this age. Only a fallback for worlds without the game's retirement flags (the
// game decides before the switch and stores the decision in +0x13C bit 26, see ml_day.cpp run_season_switch).
// `scale` multiplies the age's probability (RetireScale::of, 1 = by age only).
bool retires(int age, competition::Xorshift128& rng, double scale = 1.0);

// Who gets the retirement flag depends on the rating, not on age alone: on probes 42 (30 June 2021) and 47 (30 June 2022) the flagged club
// players of 27 to 32 have ratings 2 to 4 below the others of their age, and the share flagged falls from 0.07 to 0.00 (age 27 to 29), 0.20 to
// 0.05 (30 to 32), 0.29 to 0.14 (33 to 35) between ratings of 64 and 75 or more (rating_drift flag:, docs/ml-audit-2026-11-16.md). The rule behind
// is not read. Ours (calibrated, level 3): weight w = exp(-k(age) * max(0, rating - 70.5)), k(age) = 0.5 * exp(-0.231 * (age - 28)), and the
// probability is the age's probability times w / mean(w of the candidates of that age), so the number retiring by age stays the age model's.
class RetireScale {
 public:
  void add(int age, int rating);
  double of(int age, int rating) const;  // 1 when no candidate of that age was added
  static double weight(int age, int rating);

 private:
  std::array<double, 46> sum_{};
  std::array<int, 46> n_{};
};

// New age-16 player that takes over a retiree's record.
DevPlayer make_regen(competition::Xorshift128& rng);

}  // namespace pes::team
