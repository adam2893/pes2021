// The pages behind "Club Account Balance", "Budget Report" and "Budget Settings" of the career's main menu.
#pragma once
#include <cstdint>

#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

// The session has to outlive the pages.
void open_account(Pages& pages, const CareerSession& session, uint32_t now);
void open_budget_report(Pages& pages, const CareerSession& session);
void open_budget_settings(Pages& pages, CareerSession& session, uint32_t now);

}  // namespace pes::platform
