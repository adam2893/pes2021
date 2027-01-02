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

// The world of `base` (world_of_matches) with the competitions of the mode and the people of `mode` at their teams. A cup and the KONAMI League have
// nobody in them yet (draw_teams), a league of the files has its clubs. Throws where the mode does not offer the competition.
pes::ml::World world_of_competition(const pes::vfs::Vfs& vfs, const std::string& exe, pes::ml::World base, const pes::ml::World::Mode& mode);

// Who takes part in a cup or in the KONAMI League, by lot; a cup of the files begins with what they say of it (`by_lot` false; ml/cup_draw.h). `base` is
// the world w was made of.
void draw_teams(const pes::vfs::Vfs& vfs, const std::string& exe, const pes::ml::World& base, pes::ml::World& w, const pes::ml::MlTables& t,
                pes::competition::Xorshift128& rng, bool by_lot);

// The first day: 1 July 2020, or 1 January for a cup and for the leagues of the calendar year; the calendar, the fixtures and the line-ups. Returns what
// could not be built.
std::vector<std::string> begin_competition(const pes::vfs::Vfs& vfs, const std::string& exe, const pes::ml::World& base, pes::ml::World& w, const pes::ml::MlTables& t, pes::competition::Xorshift128& rng);

}  // namespace pes::platform
