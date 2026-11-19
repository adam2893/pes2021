// Private helpers shared by the Master League implementation files (src/game/ml/*.cpp). Not part of the public API (ml_day.h);
// a helper used by one file only stays in that file.
#pragma once
#include <cstdint>

#include "ml/ml_day.h"

namespace pes::ml::detail {

// The player's rating from his abilities (team/rating.h player_rating over the world's dev fields).
int rating_of(const World& w, uint32_t idx, const MlTables& t);

}  // namespace pes::ml::detail
