// A game of the modes League and Cup from its main menu on: the day by the rules (ml/competition_day.h), the match of a person by the pages a career has
// too. Evidence: FINDINGS 2027-01-02 (the modes League and Cup).
#pragma once
#include <cstdint>

#include "career_session.h"
#include "menu_pages.h"
#include "system_pages.h"

namespace pes::platform {

// The session holds a world with a mode (ml::World::mode) that has begun or was loaded. Everything outlives the pages.
void open_competition_mode(Pages& pages, CareerSession& session, SettingsMenu settings, uint32_t now);

}  // namespace pes::platform
