// The original's menu of a player in the negotiations: what can be done about him now, the question before it, and doing it.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"
#include "offer_page.h"
#include "ml/player_actions.h"

namespace pes::platform {

// Opens the menu over the page on top.
void open_player_menu(Pages& pages, CareerSession& session, const CareerScreens& contents, ml::view::NegotiationList list, uint32_t player, ActionCalls calls, uint32_t now);

// The same for a list that only shows players; its menu has no groups.
void open_list_menu(Pages& pages, CareerSession& session, const CareerScreens& contents, ml::view::PlayerListKind kind, uint32_t player, ActionCalls calls, uint32_t now);

}  // namespace pes::platform
