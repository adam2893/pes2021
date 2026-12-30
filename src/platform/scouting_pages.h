// "Scouting" of the negotiations: the three scouts' orders with whom they have found, and the page where an order is given.
// Evidence: FINDINGS 2026-12-30 (scouting and listed players).
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// `day_over`: see ActionCalls (offer_page.h).
void open_scouting(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t now)> day_over, uint32_t now);

}  // namespace pes::platform
