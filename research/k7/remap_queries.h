// K7 research: the remap's five dependency queries as typed functions over the production World (src/game/ml/ml_day.h) and MlTables,
// written to compare with the game's own answers (oracle_prod deps). Candidates for the production interface; not linked by production.
// Each function names the game function it reconstructs (pseudocode under private-reference/oracle/dec).
#pragma once

#include <cstdint>
#include <map>

#include "ml/ml_day.h"

namespace pes::research::k7 {

// Competition_Team_FirstLeagueRegulation (0x141510160; Competition_Team_GetLeagueRegulation 0x141510280 in mode 0): the first regulation
// in table order whose period (+0x308 >> 23 & 0x3F) is 1, 6, 11 or 49 and whose live list holds `team`; -1 when none.
int first_league_regulation(const pes::ml::World& w, uint32_t team);

// Competition_Regulation_ConfederationGroup (0x141511070): the regulation's +0x76 parent when set, then its +0x300 bits 25-28 mapped
// 0, 2 -> 2; 1 -> 0; 3 -> 5; 5 -> 1; 6 -> 4; anything else 6. 6 when the regulation is not in the table.
int confederation_group(const pes::ml::World& w, int reg);

// Competition_Team_Confederation (0x1415111C0). `country_group`: country id -> the country record's +0x48 bits 22-24 (EditData country
// table +0x1843F20; the record of the first id when the id is absent, as FUN_1414BB0B0 falls back to the first record).
// A club (+0x420 bits 26-28 = 0): its league regulation's group; group 6 falls back to the country's group through table 0x142980220.
// A national team (bits = 1): its kind (+0x41C & 0x7F) through table 0x142980250. Anything else, an invalid handle or country -1: 6.
int team_confederation(const pes::ml::World& w, const std::map<int, int>& country_group, uint32_t team);

// Regulation_GetCalendarType (0x1415762A0): 5 for a regulation that is not league-type (Competition_Regulation_IsLeagueType: type below 16
// with its bit set in 0xF9C2), except 99; else the zone of its country index (+0x30C >> 7 & 0x3F, Competition_Country_Zone with the
// 24-row table and {0x18, 1}); 0 for regulation 99.
int calendar_type(const pes::ml::World& w, const pes::ml::MlTables& t, int reg);

}  // namespace pes::research::k7
