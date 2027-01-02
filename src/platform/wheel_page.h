// The wheel of cards the original chooses a team or a country with, one page for each level.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"
#include "ml/player_search.h"
#include "screens/team_wheel_view.h"

namespace pes::platform {

struct Wheel {
  uint32_t title;
  std::string above;
  std::vector<screens::TeamWheelView::Card> cards;
  std::function<std::vector<uint32_t>(size_t card)> players;   // these two may be missing: whom the page lists beside the wheel,
  std::function<void(screens::TeamWheelView& view, size_t card)> beside;   // or what else it shows there
  std::function<void(size_t card, uint32_t now)> taken;        // not called for a card that is unavailable
};
void open_wheel(Pages& pages, const CareerSession& session, Wheel wheel, uint32_t now);

// "Select Team": the leagues, then the clubs of one of them. The pages stay open; `taken` closes them.
struct ClubWheel {
  bool leagues_only = false;                          // without the clubs that play in no league of the game
  bool nations = false;                               // after the clubs the national teams by parts of the world
  bool match = false;                                 // for a match outside a career: as the files group them
  bool classics = false;                              // the classic teams after the nations
  bool stored = false;                                // at the end a group without clubs: one saved from a career
  bool new_career = false;                            // the leagues are explained: a new manager chooses
  int league = -1;                                    // a regulation: only the clubs of this league, without the page before them
  std::optional<std::vector<int>> only;               // instead of the choices above: the groups with these keys; a single one is opened at once
  std::function<bool(uint32_t club)> unavailable;     // may be missing
  std::function<void(uint32_t club, uint32_t now)> taken;
};
// The first level of that page: each group of clubs or national teams with its card; and the card of a team on the second.
struct TeamGroups {
  std::vector<ml::view::ClubGroup> groups;
  std::vector<screens::TeamWheel::Card> cards;
};
TeamGroups team_groups(const Pages& pages, const CareerSession& session, const ClubWheel& wheel);
screens::TeamWheel::Card team_card(const CareerSession& session, const CareerScreens& contents, uint32_t team, bool unavailable = false);
void open_club_wheel(Pages& pages, const CareerSession& session, const CareerScreens& contents, ClubWheel wheel, uint32_t now);

// What the pages a league is chosen on tell about it.
screens::LeagueInfo league_info(const CareerSession& session, int league);

// "Nationality/Region": the parts of the world, then the countries of one of them. The pages stay open as well.
struct CountryWheel {
  bool players = true;                                // the best of a country beside it
  std::function<void(int country, uint32_t now)> taken;
};
void open_country_wheel(Pages& pages, const CareerSession& session, CountryWheel wheel, uint32_t now);

}  // namespace pes::platform
