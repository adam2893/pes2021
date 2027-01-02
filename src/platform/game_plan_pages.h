// "Game Plan": the eleven, the tactics and the settings of the manager's club, as the original's pages change them, or of another club. The rules are ml::plan's.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Nothing opens without a club.
void open_game_plan(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now);   // of his club or his national team
// Before a match outside a career: of `team`, with the other one beside it.
void open_match_plan(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t other, bool home, uint32_t now);
// The plan of any team of the career, to look at only. False, and nothing opens, for a team without players.
bool open_team_plan(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now);

}  // namespace pes::platform
