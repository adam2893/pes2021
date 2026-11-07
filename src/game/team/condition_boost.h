// ML_UserClub_ConditionBoost (game 0x14153E490, confidence probable). fidelity: exact for the draw and shuffle
// path, replayed against tests/behaviour/competition/boost_run39_2026-11-07.txt (model: src/tools/analysis/boost39.py).
// The phase class / devcat / trait tables live in the exe; the caller supplies them per player.
#pragma once
#include <array>
#include <span>
#include <vector>
#include "competition/league_order.h"

namespace pes::team {

struct BoostPlayer {
  int phase_class = 0;   // boost class of the player's development phase (2, 3, 4 make a candidate)
  bool devcat6 = false;  // phase category is 6
  bool trait10 = false;
  bool trait14 = false;  // +1 level unless already 4
  int bucket = 0;        // 0..3; 0 counts as 2
  bool in_xi = false;    // formation slot 0..10
  int level = 0;         // condition level 0..4, updated in place
};

// Per development phase (23 rows, exe 0x142984F60 + phase * 0x24): boost class (byte +1) and the five trait ids
// (i32 at +0x10, 16 = none). Phases 0 and >= 23 count as class 0 without traits.
struct BoostPhaseTable {
  std::vector<int> cls;
  std::vector<std::array<int, 5>> traits;
  bool complete() const { return cls.size() == 23 && traits.size() == 23; }
};

// `squad` is in roster order. Returns N (raises granted), or -1 and no change when a trait-10 player exists
// (the game's extra pick is not modelled; consumes no rng in that case).
// shortcut: trait-10 branch unmodelled, port it when a capture has such a player.
int apply_condition_boost(std::span<BoostPlayer> squad, bool derby, competition::Xorshift128& rng);

}  // namespace pes::team
