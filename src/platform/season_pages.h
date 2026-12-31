// What the original shows as one season ends and the next begins: the clubs that change divisions, and a window about the new season.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "menu_pages.h"
#include "ml/season_turn_view.h"

namespace pes::platform {

// `done` is called when the last of them has closed.
void open_season_turn(Pages& pages, const CareerSession& session, const CareerScreens& contents, const ml::view::SeasonTurn& turn, std::function<void(uint32_t now)> done, uint32_t now);

}  // namespace pes::platform
