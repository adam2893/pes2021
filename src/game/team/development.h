// Season-switch development and retirements. fidelity: approximate (behavioural), fitted to probe 42
// (tests/behaviour/competition/development_run42_2026-11-07.txt, day 180 -> 181). Not the game's formula.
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

// Adds the season's deltas: each ability draws up / down / unchanged (-1/0/+1) from its per-age-band share (probe 42) and
// clamps to 40..99. Age is not advanced.
// Outfield players never change abilities 2 and 14..17 (goalkeeper skills sit at 40 in the data).
void apply_season_development(DevPlayer& p, competition::Xorshift128& rng);

// Retirement decision for a player of this age. Only a fallback for worlds without the game's retirement flags (the
// game decides before the switch and stores the decision in +0x13C bit 26, see ml_day.cpp run_season_switch).
bool retires(int age, competition::Xorshift128& rng);

// New age-16 player that takes over a retiree's record.
DevPlayer make_regen(competition::Xorshift128& rng);

}  // namespace pes::team
