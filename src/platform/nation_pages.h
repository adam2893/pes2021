// What the manager of a national team has for it: the submenu "National Teams", its schedule, and the submenu "Club Team" that takes the place of his club's
// entries on a day his national team plays.
#pragma once
#include <cstdint>
#include <functional>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// `available`: whether an entry of the career's menu can be taken now, by its number; `is_new`: whether it has the mark of something new; `taken`: what one of them does.
using EntryOpen = std::function<bool(uint8_t entry)>;
using EntryTaken = std::function<void(uint8_t entry, uint32_t now)>;
void open_national_teams(Pages& pages, const EntryOpen& available, const EntryOpen& is_new, EntryTaken taken, uint32_t now);
void open_club_team(Pages& pages, const EntryOpen& available, const EntryOpen& is_new, EntryTaken taken, uint32_t now);
void open_national_schedule(Pages& pages, const CareerSession& session, const CareerScreens& contents);

}  // namespace pes::platform
