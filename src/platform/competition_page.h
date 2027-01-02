// "Competition Info" of the career: the categories, the competitions of one, and a question about what to look at.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// What there is about one of them, as a page of its own: the modes with a single competition.
void open_competition(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::ListedCompetition& c, uint32_t now);
void open_own_competitions(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);   // those of the manager's club
void open_competitions(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);   // all of them have to outlive the page

}  // namespace pes::platform
