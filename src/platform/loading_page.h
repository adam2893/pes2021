// "Game Tips", which the original shows while it loads a match. Nothing is loaded here, so how long the page stays is a placeholder (docs/s1b-obligations.md
// section 10, PH-L1); which tip is shown is the original's rule. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <functional>

#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Opens the page; `then` is called when its time is over and has to close it. `dark`: over black, as at a rematch, not over the menus' background.
void open_loading(Pages& pages, CareerSession& session, bool dark, std::function<void(uint32_t now)> then, uint32_t now);

}  // namespace pes::platform
