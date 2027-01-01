// The pages of the career's main menu about the manager's club as a whole: "Player Status" and "Edit Player Number"; and the head with the club's name that stands over many pages.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

ui::Scene club_head(Pages& pages, const CareerSession& session, const CareerScreens& contents);   // the manager's club

// Session and contents have to outlive the pages. Nothing opens while the manager has no club.
// "Player Status": who is called up, who is absent, who comes or goes.
void open_player_status(Pages& pages, CareerSession& session, const CareerScreens& contents);
// "Club Performance": the competitions of the club and what its players did in them.
void open_club_performance(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t now);
// What the players of any club did in its competitions this season.
void open_player_records(Pages& pages, const CareerSession& session, const CareerScreens& contents, uint32_t team);
void open_team_roles(Pages& pages, const CareerSession& session, uint32_t now);   // "Team Role List"
void open_shirt_numbers(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now);   // of his club or his national team

}  // namespace pes::platform
