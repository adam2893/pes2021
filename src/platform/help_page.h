// The help window as a page over another one.
#pragma once
#include <cstdint>

#include "menu/help_topics.h"
#include "menu_pages.h"

namespace pes::platform {

void open_help(Pages& pages, const menu::HelpChapter& chapter, uint32_t now);
void open_help(Pages& pages, const menu::HelpTopic& topic, uint32_t now);    // what a page explains by itself
ui::ButtonHint help_hint(const Pages& pages);                                // names the button on the pages that have an explanation

}  // namespace pes::platform
