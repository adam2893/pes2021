// The career's mailbox as a page: the mail with the focus is read, and says so in the career.
#pragma once
#include <cstdint>

#include "career_screens.h"
#include "career_session.h"
#include "menu_pages.h"

namespace pes::platform {

void open_mailbox(Pages& pages, CareerSession& session, const CareerScreens& contents, uint32_t now);   // all of them have to outlive the page

}  // namespace pes::platform
