// The pages about awards: "Individual Titles" of the career menu, and the titles and the eleven of a competition.
#pragma once
#include <functional>
#include <optional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

void open_award_list(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);
// regulation: the one that holds the awards; head: of the page; title: "Team of the Season" or "... of the Tournament".
void open_titles(Pages& pages, const CareerSession& session, const CareerScreens& contents, int regulation, ui::PageHead head);
void open_season_eleven(Pages& pages, const CareerSession& session, const CareerScreens& contents, int regulation, ui::PageHead head, uint32_t title);

// The same as it comes by itself after the league's last round, with the staff's words over it; `done` runs when it is left.
void announce_season_eleven(Pages& pages, const CareerSession& session, const CareerScreens& contents, int regulation, std::function<void(uint32_t now)> done);

}  // namespace pes::platform
