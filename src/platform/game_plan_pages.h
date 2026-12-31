// "Game Plan": the eleven, the tactics and the settings of the manager's club, as the original's pages change them. The rules are ml::plan's.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Nothing opens without a club.
void open_game_plan(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
