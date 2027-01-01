// "New" of Master League: the pages a career is begun with, in the original's order.
#pragma once
#include <cstdint>
#include <functional>

#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// The career that was open is closed: the pages show the game as it is before one. `begun` is called when the career stands, with the pages still open.
void open_career_start(Pages& pages, CareerSession& session, std::function<void(uint32_t now)> begun, uint32_t now);

}  // namespace pes::platform
