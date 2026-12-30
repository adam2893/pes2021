// "Manager Offers": who wants the manager, clubs and nations; he accepts or declines, and asks a club himself.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Session and contents have to outlive the pages.
void open_offers(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
