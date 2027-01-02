// "New" of the modes League and Cup: the choice of the competition, its rules where a person may set them, the general settings, the team or with several
// people the team and the personal preset of each, and the places of the teams in a KONAMI League or KONAMI Cup. Evidence: FINDINGS 2027-01-02 (the modes League and Cup).
#pragma once
#include <cstdint>
#include <functional>

#include "career_session.h"
#include "menu_pages.h"
#include "option_pages.h"

namespace pes::platform {

// The game that was open is closed. `begun` is called when the new one stands on its first day, with the pages still open.
void open_competition_start(Pages& pages, CareerSession& session, const UserSettings& user, ml::World::Mode::Kind kind, std::function<void(uint32_t now)> begun, uint32_t now);

}  // namespace pes::platform
