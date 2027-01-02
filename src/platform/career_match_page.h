// A career's match day: the menu before the match and the page of who plays. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu/match_settings.h"
#include "menu/side_choice.h"
#include "menu_pages.h"
#include "system_pages.h"

namespace pes::platform {

// The manager has a match today. `kick_off` is called once the menu has gone: what was changed of his game plan stays; back from the menu it is lost.
// Everything but that function outlives the pages.
void open_career_match(Pages& pages, CareerSession& session, const CareerScreens& contents, const SettingsMenu& settings, const menu::SideChoice& sides,
                       std::function<void(const menu::KickOff&, uint32_t now)> kick_off, uint32_t now);
void open_participants(Pages& pages, menu::SideChoice& sides, const UserSettings& user, uint32_t now);

}  // namespace pes::platform
