// Tables read straight from the installed PES2021.exe on disk (host side only; exe addresses live here).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/derby.h"

namespace pes::platform {

// DrawPots slot table for n entrants (n*4 bytes of i32); empty if n has no table or the read fails.
std::vector<int32_t> read_slot_table(const std::string& exe, unsigned n);

// Rival pair table: 0x50 pairs of i32; empty on failure.
std::vector<pes::competition::RivalPair> read_rival_pairs(const std::string& exe);

}  // namespace pes::platform
