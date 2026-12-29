// K7 research: Competition_Team_Confederation as a typed function over the production World (src/game/ml/ml_day.h), written to compare
// with the game's own answer (oracle_prod deps). The other remap queries are production (ml/regulation_queries.h). Not linked by production.
#pragma once

#include <cstdint>
#include <map>

#include "ml/ml_day.h"

namespace pes::research::k7 {

// Competition_Team_Confederation (0x1415111C0). `country_group`: country id -> the country record's +0x48 bits 22-24 (EditData country
// table +0x1843F20; the record of the first id when the id is absent, as FUN_1414BB0B0 falls back to the first record).
// A club (+0x420 bits 26-28 = 0): its league regulation's group; group 6 falls back to the country's group through table 0x142980220.
// A national team (bits = 1): its kind (+0x41C & 0x7F) through table 0x142980250. Anything else, an invalid handle or country -1: 6.
int team_confederation(const pes::ml::World& w, const std::map<int, int>& country_group, uint32_t team);

}  // namespace pes::research::k7
