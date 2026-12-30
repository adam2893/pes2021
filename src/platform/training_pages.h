// The pages behind "Training", "Youth Team Training" and "Skill Training" of the career's main menu; the lists of players around them: squad_page.h.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Session and contents have to outlive the pages. How one player is trained; `then` is called when that was chosen anew and the page is closed.
void open_training(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t player, bool youth, std::function<void(uint32_t now)> then, uint32_t now);
void open_skill_training(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
