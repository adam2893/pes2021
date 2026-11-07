// ML_YoungPlayer_WeeklyRoll (game 0x1412DDC40, draws at 0x1412DE165; confidence probable). fidelity: exact for the
// draw bounds, replayed on probe 40 (tests/game/weekly_roll_test.cpp; model: src/tools/analysis/weekly40.py).
// The event a hit triggers is not modelled; the function returns the players whose draw was below 100.
// The percent table (22 rows at exe 0x1428C3A80) is read by the platform layer and passed in.
#pragma once
#include <cstdint>
#include <span>
#include <vector>
#include "competition/league_order.h"

namespace pes::team {

struct YoungRollRow {
  int age = 0;
  bool in_xi = false;
  float percent = 0;
};

struct RollPlayer {
  uint32_t id = 0;         // caller's player key, returned for hits
  int age = 0;
  bool in_xi = false;      // among the first 11 formation slots
  bool available = true;   // days-out byte (+0x148) is 0
};

struct RollTeam {
  bool skipped = false;    // the exe's per-team skip flags (+0x420 mask, +0x41C kind)
  bool user_club = false;  // the user's club is not rolled for
  std::vector<RollPlayer> roster;
};

// Teams in record order, roster in team order. Draw per player: Below(int(100 / percent * 100)) in float32,
// a hit is a draw below 100. Rows: first with the player's age and XI flag; age < 15 gives 0.2; no row or
// percent < 0.01 draws nothing; percent >= 100 is a hit without a draw.
std::vector<uint32_t> weekly_young_roll(std::span<const RollTeam> teams, std::span<const YoungRollRow> table,
                                        competition::Xorshift128& rng);

}  // namespace pes::team
