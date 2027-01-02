// The lists of players with one value each and, beside them, what is known of the one with the focus: "Squad List" of the career's main menu, and in the
// negotiations who a scout or the search has found, "Listed Players" and the choice of a player for an offer; the lists of the trainings.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// Nothing opens while the manager has no club. Session and contents have to outlive the page.
void open_nation_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);        // the squad of his national team
void open_nation_selection(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);   // "National Team selection": one man for another
void open_squad_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);
// "Squad List" of another team, to look at only. False, and nothing opens, for a team without players.
bool open_team_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t now);
// "Player Info" of the page "Edit Player Number": that player alone, to look at only.
void open_number_player(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t team, uint32_t player, uint32_t now);
// Neither list may be empty when it opens. `day_over`: see ActionCalls. `found`: who a scout or the search has found; it is asked again after something was done.
void open_found_players(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<std::vector<uint32_t>()> found, bool by_scout, std::function<void(uint32_t now)> day_over, uint32_t now);
void open_listed_players(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t now)> day_over, uint32_t now);
// The same list as the choice of the player an offer gives in exchange: the club's own players, and nobody (kNoExchange) in the first row. `taken` is called
// when the page is closed; a player the game does not let go is refused in its words.
void open_exchange_list(Pages& pages, CareerSession& session, const CareerScreens& contents, std::function<void(uint32_t player, uint32_t now)> taken, uint32_t now);
// How each of the club's players, or of its youth team, is trained; a player's page (training_pages.h) opens from it. Nothing opens for an empty youth team.
void open_training_list(Pages& pages, CareerSession& session, const CareerScreens& contents, bool youth, uint32_t now);
// "Favorite Players" of the manager's office: the club's players with a box for each; who is ticked is registered with the next day.
void open_favourites_list(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);
// The choice of who learns a skill, among `players` (not empty). `taken`: as for the exchange.
void open_skill_players(Pages& pages, CareerSession& session, const CareerScreens& contents, std::vector<uint32_t> players, std::function<void(uint32_t player, uint32_t now)> taken, uint32_t now);

}  // namespace pes::platform
