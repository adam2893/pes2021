// The grounds and the balls a match outside a career can choose from, out of the game's tables. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <vector>

#include "menu/match_settings.h"

namespace pes::menu {

using Table = std::vector<uint8_t>;   // the rows of a file without its wrapping

// Stadium.bin, StadiumOrder.bin and data_st_list.bin: those with a place in the order, then the two of the game's own that have none.
std::vector<Ground> all_grounds(const Table& stadium, const Table& list);
std::vector<Ground> friendly_grounds(const Table& stadium, const Table& order, const Table& list);

// The six of the European championship, in the order of its page.
std::vector<Ground> european_grounds(const Table& stadium, const Table& list);

// Ball.bin and BallCondition.bin: those with this condition.
inline constexpr uint8_t kNoCompetition = 0, kEuropeanBall = 53;
std::vector<Ball> friendly_balls(const Table& ball, const Table& condition, uint8_t of = kNoCompetition);

}  // namespace pes::menu
