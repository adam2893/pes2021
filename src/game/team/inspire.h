// What a player "inspires" his team mates to do: 0, 1 or 2 stars. The squad list shows it, and in a match his team mates go by it. 0x141513A50
#pragma once

#include <array>

namespace pes::team {

enum class Inspires { dribbling, low_pass, lofted_pass };
// `fields`: his data by Player_GetField's numbers; `position`: the one he is registered at, 0 to 12.
int inspire_stars(const std::array<int, 108>& fields, int position, Inspires what);

}  // namespace pes::team
