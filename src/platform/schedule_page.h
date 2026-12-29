// The original's schedule in the running program: the season by day, the opponent of each match, and the round a match belongs to.
#pragma once
#include "career_screens.h"
#include "menu_pages.h"

namespace pes::platform {

void open_schedule(Pages& pages, const CareerSession& session, const CareerScreens& contents);

}  // namespace pes::platform
