// The staff's letter on the last day of the transfer window.
#pragma once
#include <cstdint>
#include <functional>

#include "menu_pages.h"
#include "player_screens.h"

namespace pes::platform {

// `hours`: how many are left after what was just done; 0: the window is closed. `read` runs when the letter is closed, by the player or, while hours are
// left, by itself after a while. The original shows it as long as the clubs do their business; here that is done before it opens.
void open_hours_left(Pages& pages, const CareerSession& session, uint32_t hours, std::function<void(uint32_t now)> read, uint32_t now);

}  // namespace pes::platform
