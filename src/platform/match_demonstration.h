// A match of two whole teams in the window of the menus: the match engine plays both sides, the picture is the original's models (match_scene.h). Both are made
// from one match::Setup, so they know the same clubs and the same players.
// placeholder PH-G10: an unfinished match. It has no clock, no restarts, no score and no end, so it gives no match::Report; the page says so. Slice E of the match
// engine replaces it.
#pragma once
#include <cstdint>
#include <memory>
#include <string>

#include "career_session.h"
#include "match/match_interface.h"
#include "menu_pages.h"

namespace pes::platform {

// The page closes itself. When a team cannot play or be drawn yet, a notice says which file is missing and no page opens.
void open_demonstration(Pages& pages, const CareerSession& session, const std::string& mods_dir, std::shared_ptr<const match::Setup> setup, uint32_t now);

}  // namespace pes::platform
