// The pages of an open career: its main menu, going on to the next stop, the story scenes on the way.
#pragma once
#include <cstdint>

#include "career_session.h"
#include "menu_pages.h"
#include "system_pages.h"

namespace pes::platform {

// Opens the main menu of the career that the session holds, over the page that is open.
void open_career(Pages& pages, CareerSession& session, SettingsMenu settings, uint32_t now);

}  // namespace pes::platform
