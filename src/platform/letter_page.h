// The staff's letter: what a deal did, on a page of its own, or what a page is for, over that page.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "menu_pages.h"
#include "ml/explained.h"
#include "player_screens.h"
#include "screens/staff_report_view.h"

namespace pes::platform {

// `read` runs when it is closed.
void open_letter(Pages& pages, const screens::StaffReport& content, std::function<void(uint32_t now)> read);

// The staff says something over the page.
void open_staff_note(Pages& pages, const CareerSession& session, const std::string& text, std::function<void(uint32_t now)> read = [](uint32_t) {});

// The explanation, if the career has not had it yet; `read` runs after it, or at once.
void explain_once(Pages& pages, CareerSession& session, ml::Explained what, uint32_t now, std::function<void(uint32_t now)> read = [](uint32_t) {});

}  // namespace pes::platform
