// What the original shows after a match day: the results of the round, then the table.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "menu_pages.h"

namespace pes::platform {

// `done` is called when the last of these pages has closed.
void open_round(Pages& pages, const CareerSession& session, const CareerScreens& contents, const pes::ml::view::RoundView& round, std::function<void(uint32_t now)> done, uint32_t now);

}  // namespace pes::platform
