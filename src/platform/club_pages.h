// The pages of the career's main menu about the manager's club as a whole: "Edit Player Number"; and the head with the club's name that stands over many pages.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

ui::Scene club_head(Pages& pages, const CareerSession& session, const CareerScreens& contents);   // the manager's club

// Session and contents have to outlive the pages. Nothing opens while the manager has no club.
void open_shirt_numbers(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
