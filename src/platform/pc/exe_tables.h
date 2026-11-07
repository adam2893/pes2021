// Tables read straight from the installed PES2021.exe on disk (host side only; exe addresses live here).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/derby.h"
#include "team/dev_sample.h"
#include "team/rating.h"
#include "team/weekly_roll.h"

namespace pes::platform {

// DrawPots slot table for n entrants (n*4 bytes of i32); empty if n has no table or the read fails.
std::vector<int32_t> read_slot_table(const std::string& exe, unsigned n);

// Rival pair table: 0x50 pairs of i32; empty on failure.
std::vector<pes::competition::RivalPair> read_rival_pairs(const std::string& exe);

// Team rating tables (player value weights etc.); complete() is false on failure.
pes::team::RatingTables read_rating_tables(const std::string& exe);

// Young-player weekly roll percent table (22 rows of {age byte, XI byte, pad, float} at 0x1428C3A80); empty on failure.
std::vector<pes::team::YoungRollRow> read_young_roll_table(const std::string& exe);

// Development tables for the daily sample and record; complete() is false on failure.
pes::team::DevTables read_dev_tables(const std::string& exe);

}  // namespace pes::platform
