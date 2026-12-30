// "Squad List" of the career's main menu: the club's players with one value each, and beside them what is known of the one with the focus.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Nothing opens while the manager has no club. Session and contents have to outlive the page.
void open_squad_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);
// The same list as the choice of the player an offer gives in exchange: the club's own players, and nobody (kNoExchange) in the first row. `taken` is called
// when the page is closed; a player the game does not let go is refused in its words.
void open_exchange_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t player, uint32_t now)> taken, uint32_t now);

}  // namespace pes::platform
