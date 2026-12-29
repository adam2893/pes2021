// What the original shows after a match day: the results of the round, then the table.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "menu_pages.h"

namespace pes::platform {

// `done` is called when the last of these pages has closed.
void open_round(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::RoundView& round, std::function<void(uint32_t now)> done, uint32_t now);

// A round as the schedule opens it: a few matches at a time, turned with the shoulder buttons, left with the button for "return".
void open_fixtures(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::RoundView& round);

// The table of a competition, left with the button for "return". False: it is a group's small one, whose page is not built yet (UI-P12).
bool open_table(Pages& pages, const CareerSession& session, const CareerScreens& contents, int competition);

}  // namespace pes::platform
