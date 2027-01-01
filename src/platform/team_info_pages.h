// "Team Information" of the career menu's "Database": any club's game plan, squad, manager and what its players did this season. Everything is to look at only.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// The wheel of the clubs, then the question what of the chosen one is to be seen. Session and contents have to outlive the pages.
void open_team_information(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);
// "Manager Info": who manages a club of the career, and its two tactics.
void open_manager_info(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now);

}  // namespace pes::platform
