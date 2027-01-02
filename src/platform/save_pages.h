// The pages with the saves on file, of the careers and of the modes League and Cup: one to load, one to save.
#pragma once
#include <cstdint>
#include <functional>

#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// `loaded` is called when a slot has been chosen and read, after the page has closed itself.
void open_load_page(Pages& pages, CareerSession& session, CareerSession::Kind kind, std::function<void(uint32_t now)> loaded, uint32_t now);
// It closes itself once the career is saved. `automatic`: with that the career saves itself from now on, into the same place.
void open_save_page(Pages& pages, CareerSession& session, uint32_t now, bool automatic = false);

void open_auto_save(Pages& pages, CareerSession& session, uint32_t now);   // "Auto-save": asks, and where it is switched on saves
void show_saving(Pages& pages, std::function<void(uint32_t now)> then);   // nothing but the folder, as long as the original needs to save by itself

// The same two lists over the team files (ml/save_slots.h, ml/stored_team.h): the open career's club is saved; a file's number is given to `chosen`.
void open_team_save_page(Pages& pages, CareerSession& session, uint32_t now);
void open_team_load_page(Pages& pages, CareerSession& session, std::function<void(int slot, uint32_t now)> chosen, uint32_t now);

}  // namespace pes::platform
