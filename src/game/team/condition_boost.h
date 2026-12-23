// ML_UserClub_ConditionBoost (game 0x14153E490). fidelity: exact against the emulated function on captured squads, levels and generator
// (src/tools/oracle/spec_condition_boost.py), and against the draws of tests/behaviour/competition/boost_run39_2026-11-07.txt.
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
  bool trait10 = false;  // one of these players, drawn, replaces the drawn number of raises by one his own level sets
  bool trait14 = false;  // +1 level unless already 4
  int bucket = 0;        // 0..3; 0 counts as 2
  bool in_xi = false;    // formation slot 0..10
  bool poor_last_match = false;  // trait 6, and he played in the club's last match with a rating above 0 and below 6.0
  int rating = 0;        // Player_GetPositionRatingByRef code 0xD; read only when a player has poor_last_match
  int level = 0;         // condition level 0..4, updated in place
};

// Per development phase (23 rows, exe 0x142984F60 + phase * 0x24): boost class (byte +1) and the five trait ids
// (i32 at +0x10, 16 = none). Phases 0 and >= 23 count as class 0 without traits.
struct BoostPhaseTable {
  std::vector<int> cls;
  std::vector<std::array<int, 5>> traits;
  bool complete() const { return cls.size() == 23 && traits.size() == 23; }
};

// `squad` is in roster order. Returns N, the raises to grant.
int apply_condition_boost(std::span<BoostPlayer> squad, bool derby, competition::Xorshift128& rng);

}  // namespace pes::team
