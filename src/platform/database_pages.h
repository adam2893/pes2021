// The pages of the career menu's "Database" beside the competitions (competition_page.h).
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

void open_club_ranking(Pages& pages, const CareerSession& session, const CareerScreens& contents);
void open_nation_ranking(Pages& pages, const CareerSession& session, const CareerScreens& contents);
void open_transfer_news(Pages& pages, const CareerSession& session);

}  // namespace pes::platform
