// Team rating: the key Competition_TeamList_SortByValueDesc sorts by (Team_GetRatingValue type 6).
// Port of the exe's per-player value and the top-11 average. fidelity: exact, verified 330 of 330 team keys
// against a recorded capture (tests/game/team_rating_test.cpp). Table values come from the caller (read from the exe).
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <span>
#include <vector>

namespace pes::team {

constexpr size_t kGetters = 0x29;

struct StatTerm {  // a row of the table of the composite ratings (0x14297FB80, 59 rows)
  int32_t stat = 0, field = 0;
  bool added = false;  // else averaged with the stat's other rows
  float weight = 0;
};

struct RatingTables {
  std::vector<int32_t> pairs;         // 0x27 (getter id, slot) pairs, flat
  std::vector<int32_t> positions;     // 13
  std::vector<int32_t> slots;         // 23
  std::vector<int32_t> weights;       // 23*13, term k for position index u at u + 13*k
  std::vector<int32_t> bonus_natural; // 13
  std::vector<int32_t> bonus_canplay; // 13, off position with playable flag 1
  std::vector<int32_t> bonus_nopos;   // 13, off position with flag >= 2 (or no flag slot)
  std::vector<int32_t> slots22;       // 22
  std::vector<int32_t> table;         // 100
  std::vector<StatTerm> stat_terms;   // 59
  bool complete() const {
    return stat_terms.size() == 59 && pairs.size() == 0x27 * 2 && positions.size() == 13 && slots.size() == 23 && weights.size() == 23 * 13 &&
           bonus_natural.size() == 13 && bonus_canplay.size() == 13 && bonus_nopos.size() == 13 &&
           slots22.size() == 22 && table.size() == 100;
  }
};

// Registered-position code (getter 0) -> rating position code.
int position_code(int reg);

// getters: values by getter id as pesdb::player_getters returns them. Result 40..109 (caller truncates to a byte).
int player_rating(const std::array<int32_t, kGetters>& getters, const RatingTables& t);

// Player_RatingAtPosition (0x141E5B540) at rating position code `code`: natural bonus and the 60:40 curve blend at
// the registered position, the playable-flag bonuses elsewhere; 40..109. 0x46 for a code not in the table.
int rating_at_code(const std::array<int32_t, kGetters>& getters, const RatingTables& t, int code);

// Player_GetPositionRating (0x1414E2120): raw position (0..12, 0xD = registered) and condition level; level 2 leaves
// the rating, levels 0..4 add -10 %, -5 %, 0, +5 %, +10 % of it (truncated, byte arithmetic) and clamp to 40..109.
int position_rating(const std::array<int32_t, kGetters>& getters, const RatingTables& t, int raw_pos, int cond);
// PlayerSearch_PositionIdxToField (0x1414C0220): the Player_GetField id of a raw position's playable flag (0..12, table 0x142978F90);
// -1 for any other code. FUN_1414E1FA0 returns the same 13 ids (read 2026-12-04, private-reference/b10/notes.md).
int position_field(int raw_pos);
// The playable flag of a raw position (0..12): the getter position_field names; 0 for any other code.
int position_flag(const std::array<int32_t, kGetters>& getters, int raw_pos);

// Lineup_RoleScore (0x14150FD00) of set-piece role 0..5, or 6 for joining the attack: Player_StatRating (0x1415092B0) of the role's composite stat, 40..99. `value` gives a
// Player_GetField id. The two stats with a rule of their own (8 and 18) are no role's.
int taker_score(int role, const std::function<int32_t(int field)>& value, const RatingTables& t);

// Sum of the 11 highest (list padded with zeros to 40) / 11, clamped to 40..99.
int team_rating(std::span<const uint8_t> player_ratings);

}  // namespace pes::team
