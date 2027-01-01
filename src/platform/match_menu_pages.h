// The menu before a match that belongs to no career, and its pages. Evidence: FINDINGS 2027-01-02 (matches outside the career).
#pragma once
#include <cstdint>
#include <functional>

#include "menu/match_settings.h"
#include "menu/strips.h"
#include "menu_pages.h"

namespace pes::platform {

// "General Settings", "Stadium" and "Strip". What is changed counts at once; the settings outlive the page.
void open_match_rules(Pages& pages, menu::MatchRules& rules, uint32_t now);
void open_match_place(Pages& pages, menu::MatchPlace& place, uint32_t now);
void open_match_strips(Pages& pages, menu::MatchStrips& strips, uint32_t now);

}  // namespace pes::platform
