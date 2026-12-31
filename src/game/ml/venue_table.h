// Constructor stage K5a (docs/ml-constructor-plan-2026-11-20.md sections 14-15): the venue tables the match filing picks stadiums from
// (competition::VenueData), as the pesdb loaders build them at load. Pure logic on unwrapped table bytes.
//
// Stadium list (Pesdb_LoadStadiums 0x1414F4A80 through Pesdb_CollectStadiums 0x1414F0200; EditData +0x18378A0, 200-byte records,
// count +0x183AB68): the Stadium.bin rows (392 bytes, id u16 at +4) whose id is in the available-stadium set, sorted by id ascending.
// The set is built by 0x1414FEB50 from a list resource whose source is not read; `available` stands for it (nullopt = every row).
//
// Stadium / regulation-kind / weight pairs (Pesdb_LoadStadiumWeights 0x1414F5080; EditData +0x183B0F8, 8-byte entries, count
// +0x183C098): the first 500 StadiumWeight.bin rows in file order, each copied by StadiumWeight_CopyRow 0x1414FD9C0 (u16 stadium at +0,
// kind byte +4, weight bits 8-14 of dword +4).
//
// Not built: the stadium records' other fields (name, the four flags at +0xC1..+0xC4 from StadiumOrder.bin) and the order table at
// +0x183ABF4 (StadiumOrder.bin, StadiumOrderInConfederation.bin); the filing code does not read them.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "competition/filing.h"

namespace pes::ml {

// stadium: unwrapped Stadium.bin; weight: unwrapped StadiumWeight.bin.
pes::competition::VenueData build_venue_table(const std::vector<uint8_t>& stadium, const std::vector<uint8_t>& weight,
                                              const std::optional<std::set<uint16_t>>& available = std::nullopt);

// The seats of each ground: bits 0-19 of the row's first dword (Stadium_GetField 0x1414E08B0, field 6).
std::map<int, uint32_t> ground_capacities(const std::vector<uint8_t>& stadium);
// Their names in Latin letters: the row's second text, at +0xBD (seen in the file; the first, at +8, is Japanese, the third a code).
std::map<int, std::string> ground_names(const std::vector<uint8_t>& stadium);

}  // namespace pes::ml
