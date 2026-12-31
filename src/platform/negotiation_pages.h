// "Negotiations" of a career: the six tiles and the pages behind them.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// `day_over`: something done there took the last hour of the transfer deadline day.
void open_negotiations(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t now)> day_over, uint32_t now);

}  // namespace pes::platform
