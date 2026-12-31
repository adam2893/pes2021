// "Management Career" of the career's main menu: the manager's titles, his seasons, his favourite players and who offers him a post.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Session and contents have to outlive the pages.
void open_management(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
