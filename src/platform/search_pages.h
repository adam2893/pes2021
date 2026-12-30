// "Advanced Search" of the negotiations: the page with what is asked for, and what each of its rows opens.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// The conditions stay in the session. `day_over`: see ActionCalls. Session and contents have to outlive the page.
void open_search(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t now)> day_over, uint32_t now);

}  // namespace pes::platform
