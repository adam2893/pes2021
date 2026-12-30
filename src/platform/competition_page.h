// "Competition Info" of the career: the categories, the competitions of one, and a question about what to look at.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

void open_own_competitions(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);   // those of the manager's club
void open_competitions(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);   // all of them have to outlive the page

}  // namespace pes::platform
