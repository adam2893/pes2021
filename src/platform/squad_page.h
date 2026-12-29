// "Squad List" of the career's main menu: the club's players with one value each, and beside them what is known of the one with the focus.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Nothing opens while the manager has no club. Session and contents have to outlive the page.
void open_squad_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);

}  // namespace pes::platform
