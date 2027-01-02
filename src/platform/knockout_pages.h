// The original's pages of a competition's knockout rounds and qualifying ties, turned with the shoulder buttons and left with the button for "return".
// False: there is nothing that the page can show.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "menu_pages.h"

namespace pes::platform {

bool open_playoffs(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::ListedCompetition& c, ui::PageHead head);
bool open_knockout(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::ListedCompetition& c, const screens::CompetitionName& shown,
                   std::function<void(uint32_t now)> done = nullptr);   // done: after a match day it is left with the button for "Next" instead, and then this is called

}  // namespace pes::platform
