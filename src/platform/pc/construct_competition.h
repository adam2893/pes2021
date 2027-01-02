// A game of the modes League and Cup out of the user's own files: which competitions it has, who takes part, and its first day (ml/competition_mode.h).
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "competition/league_order.h"
#include "ml/ml_tables.h"
#include "ml/competition_mode.h"
#include "vfs/vfs.h"

namespace pes::platform {

// The world of `base` (world_of_matches) with the competitions of the mode and the people of `mode` at their teams. A competition with rules of one's own
// has nobody in it yet (draw_teams), a league of the files has its clubs. Throws where the mode does not offer the competition.
pes::ml::World world_of_competition(const pes::vfs::Vfs& vfs, const std::string& exe, pes::ml::World base, const pes::ml::World::Mode& mode);

// Draws who takes part in the KONAMI League or the KONAMI Cup.
void draw_teams(const pes::vfs::Vfs& vfs, const std::string& exe, pes::ml::World& w, const pes::ml::MlTables& t, pes::competition::Xorshift128& rng);

// The first day: 1 July 2020, or 1 January for a cup and for the leagues of the calendar year; the calendar, the fixtures and the line-ups. Returns what
// could not be built.
std::vector<std::string> begin_competition(const std::string& exe, pes::ml::World& w, const pes::ml::MlTables& t, pes::competition::Xorshift128& rng);

}  // namespace pes::platform
