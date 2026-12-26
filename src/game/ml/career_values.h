// Player money values a new Master League career starts from: the club-ranking byte, the creation fame, and (stage 4) the
// player value. Pure functions on plain inputs; nothing here draws or touches world state. FINDINGS 2026-11-20 ("inputs of the
// starting budgets traced to installed data").
#pragma once
#include <cstdint>

#include "ml/finance.h"
#include "team/rating.h"

namespace pes::ml {

// Byte +0xE of a club-ranking record by the club's rank (1 = best; 0 = not ranked): 1-10 -> 9, 11-30 -> 8, 31-60 -> 7,
// 61-100 -> 6, then one less per 60 ranks down to 341-400 -> 1, and 0 beyond. fidelity: exact on the 555 clubs of the probe 52
// creation dump (the writer is not read; the buckets are the data's).
int club_rank_byte(uint32_t rank);

// The k term of Player_CreationFame (0x14150EC40) from the player-state nibble (+0x13C bits 0-3): state 0 with a team -> the
// team's rank byte capped at 9 (0 when the team has no ranking record); state 1 -> 5; states 2 and 6 -> 2; anything else -> 0.
int fame_rank_term(uint32_t state, bool has_team, int rank_byte);

// Player_CreationFame: max(0, 50 * (k + 2 * (min(cls, 7) - 12)) + 20 * rating), rating at the registered position.
// Competition_MLSetup_SetFame (0x1413209F0) stores it into +0x13C bits 6-17 only when it is at most 3000.
// fidelity: exact (17,289 of 17,289 creation players, tests/game/career_values_test.cpp).
int creation_fame(int rating, int cls, int k);
constexpr int kFameMax = 3000;

// The wage a player record starts a new career with (+0x15C): the stored wage (Player.bin bits 192..215, record +0x170) when it is
// above 0, else the wage rule (finance.h player_value, Finance_Player_WageValue) with the creation fame and the rank byte and tier
// of the club the player is assigned to in the files (the club before the setup's loan and transfer steps); no club: no team terms.
// fidelity: exact (17,289 of 17,289 creation players from files, tests/game/career_values_test.cpp).
int32_t creation_wage(uint32_t stored_wage, const WageInput& in);

// Finance_Player_WageValue (0x1415681C0), the wage of a player at any later date: the wage rule when nothing is stored, the stored wage as is
// while a stored byte is 0, else trunc(powf(rating / stored rating, |age - stored age|) x stored wage) clamped to 0..99,999,900. At creation
// the bytes hold the current age and rating, so this equals creation_wage.
// confirmed: 15 of 16 wage changes of the 29 stored-wage players on probe 114; all stored-wage renewals of probes 42, 47 and 48.
// powf is the Windows library's own (math/crt_math.h; see finance_player_value).
struct StoredWage { int32_t wage = 0; int age = 0; int stored_age = 0; int stored_rating = 0; };  // +0x170, field 0x2D, +0x178, +0x179
int32_t finance_player_wage(const StoredWage& s, const WageInput& in);

// Finance_Player_Value (0x141569090), the value Finance_InitBudgets sorts. Inputs are the record's fields:
struct ValueInput {
  int rating = 0;              // rating at the registered position (byte)
  int age = 0;                 // Player_GetField 0x2D
  int position = 0;            // registered position 0..12 (Finance_PositionValueAdj index)
  uint32_t fame = 0;           // +0x13C bits 6-17
  int cls = 0;                 // field 0x30 (capped at 7 here)
  int value_bonus = 0;         // +0x149
  bool team_valid = false;     // the player's club: rank byte and tier terms only for a valid team
  int rank_byte = 0;
  int tier = 0;
  int32_t stored_value = 0;    // +0x174
  int stored_age = 0;          // +0x178 (age when the value was stored)
  int stored_rating = 0;       // +0x179 (rating when the value was stored)
  float star_terms = 0.0f;     // Finance_Player_StarTerms (0 while the award lists are empty, as at creation)
};
// Stored branch: stored_value > 0 and both stored bytes set: trunc(f(rating / stored_rating, |age - stored_age|) x stored_value),
// f the import powf; a result of 100 or less falls through to the formula. With either stored byte
// 0 the stored value is returned as is.
// Formula: trunc(factor x ((27 / age)^2 x base)), base = Finance_Player_BaseValue, factor = Finance_Player_ValueFactor; age 0
// returns the base. Results are clamped to [1, 99,999,900].
// fidelity: the stored branch is exact while the exponent is 0 or the ratio 1 (always at creation: 56 of 56 probe 52 squad
// values); the formula branch is provisional (read from the disassembly, 5 of 5 probe 52 values).
// powf is math::crt_pow, the library's SSE2 version. Outside a match the original may run its FMA3 version. For ratings of 30 to 100 and up to 30 years
// both have to agree on all but 43 of 156,271 inputs, those whose exact power lies halfway between two floats; there the last bit is not established.
int32_t finance_player_value(const ValueInput& in);

struct World;
// Finance_Player_Value(ref, 0) of World record `idx`: rating = code 0xD at condition 2, the club's (on loan: the parent club's) tier and rank byte, the stored value with
// its stored age / rating bytes (+0x174, +0x178, +0x179). Shared by the agents' offers, the scout step and process 23's sale map.
int32_t record_value(const World& w, const pes::team::RatingTables& rt, uint32_t idx);

}  // namespace pes::ml
