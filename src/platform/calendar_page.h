// The days that pass between two stops of a career, on the original's page.
#pragma once
#include <cstdint>
#include <functional>

#include "menu_pages.h"
#include "screens/calendar_view.h"

namespace pes::platform {

// It closes itself and then calls `done`; no button does anything meanwhile, as in the original.
void open_calendar(Pages& pages, screens::CalendarContent content, std::function<void(uint32_t now)> done, uint32_t now);

}  // namespace pes::platform
