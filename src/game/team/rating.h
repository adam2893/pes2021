// Team rating: the key Competition_TeamList_SortByValueDesc sorts by (Team_GetRatingValue type 6).
// Port of the exe's per-player value and the top-11 average. fidelity: exact, verified 330 of 330 team keys
// against a recorded capture (tests/game/team_rating_test.cpp). Table values come from the caller (read from the exe).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <vector>

namespace pes::team {

constexpr size_t kGetters = 0x29;

struct RatingTables {
  std::vector<int32_t> pairs;         // 0x27 (getter id, slot) pairs, flat
  std::vector<int32_t> positions;     // 13
  std::vector<int32_t> slots;         // 23
  std::vector<int32_t> weights;       // 23*13, term k for position index u at u + 13*k
  std::vector<int32_t> bonus_natural; // 13
  std::vector<int32_t> slots22;       // 22
  std::vector<int32_t> table;         // 100
  bool complete() const {
    return pairs.size() == 0x27 * 2 && positions.size() == 13 && slots.size() == 23 && weights.size() == 23 * 13 &&
           bonus_natural.size() == 13 && slots22.size() == 22 && table.size() == 100;
  }
};

// Registered-position code (getter 0) -> rating position code.
int position_code(int reg);

// getters: values by getter id as pesdb::player_getters returns them. Result 40..109 (caller truncates to a byte).
int player_rating(const std::array<int32_t, kGetters>& getters, const RatingTables& t);

// Sum of the 11 highest (list padded with zeros to 40) / 11, clamped to 40..99.
int team_rating(std::span<const uint8_t> player_ratings);

}  // namespace pes::team
