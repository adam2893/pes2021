// The regen reset of a retired player (game 0x141534CC0, read 2026-11-13; relocated code was not involved). The retiree's record is
// kept and turned into an age-16 player: his abilities are run back through the season development to age 16, pulled toward a
// target rating by his growth word, and the growth word gets a new age adjustment (one Below(100) draw) and growth factor.
// fidelity: exact per player when the test passes (tests/game/regen_test.cpp, probe 48 dump 5 -> 6).
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "competition/league_order.h"
#include "team/development.h"
#include "team/rating.h"

namespace pes::team {

struct RegenTables {
  std::array<int32_t, 11> adjust{};                   // the age adjustment chosen by the draw, in table order
  std::array<std::array<int32_t, 12>, 8> rows{};      // per player class (key, then 11 percent weights of `adjust`)
  std::vector<std::array<int32_t, 26>> curves;        // 13 rows: growth coefficient by age column, one row per registered position
  std::vector<int32_t> curve_pos;                     // their registered-position keys
  bool complete() const { return curves.size() == 13 && curve_pos.size() == 13 && rows[7][0] == 7; }
};

// f: the player's getters by id (as World.dev[i].f: 0 registered position, 0xD goalkeeper-skill flag, 0xE.. abilities, 0x30 is passed as cls).
// age: the age before the reset; word: the growth word (age adjustment bits 24..27, factors bits 0..8 and 9..16, potential bits 17..23).
// rating_cond is the condition level of the final position rating (level 2 leaves the rating). Returns the new word; f's abilities
// are the regen's. The caller sets age 16 and the other record fields.
uint32_t regen_reset(std::array<int32_t, kGetters>& f, int age, uint32_t word, const SeasonDevTables& dev, const RatingTables& rt,
                     const RegenTables& rg, int cls, competition::Xorshift128& rng, int rating_cond = 2);

}  // namespace pes::team
