// The wheel of cards the original chooses a team or a country with, one page for each level.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"
#include "screens/team_wheel_view.h"

namespace pes::platform {

struct Wheel {
  uint32_t title;
  std::string above;
  std::vector<screens::TeamWheelView::Card> cards;
  std::function<std::vector<uint32_t>(size_t card)> players;   // may be missing
  std::function<void(size_t card, uint32_t now)> taken;        // not called for a card that is unavailable
};
void open_wheel(Pages& pages, const CareerSession& session, Wheel wheel, uint32_t now);

// "Select Team": the leagues, then the clubs of one of them. The pages stay open; `taken` closes them.
struct ClubWheel {
  bool leagues_only = false;                          // without the clubs that play in no league of the game
  std::function<bool(uint32_t club)> unavailable;     // may be missing
  std::function<void(uint32_t club, uint32_t now)> taken;
};
void open_club_wheel(Pages& pages, const CareerSession& session, const CareerScreens& contents, ClubWheel wheel, uint32_t now);

}  // namespace pes::platform
