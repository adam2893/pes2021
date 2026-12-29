// The pages of an open career: its main menu, going on to the next stop, the story scenes on the way.
#pragma once
#include <cstdint>

#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Loads a slot and opens the career's main menu over the page that is open. Throws std::runtime_error as CareerSession::load.
void open_career(Pages& pages, CareerSession& session, int slot, uint32_t now);

}  // namespace pes::platform
