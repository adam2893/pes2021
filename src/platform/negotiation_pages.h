// "Negotiations" of a career: the six tiles and the pages behind them.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

void open_negotiations(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
