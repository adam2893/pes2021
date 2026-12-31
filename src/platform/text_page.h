// The original's dialog a text is typed in, over the page that is open.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "menu_pages.h"

namespace pes::platform {

// `taken` gets the text after the dialog is closed; not called when it is left without one.
void open_text(Pages& pages, std::string title, std::string text, std::function<void(std::string text, uint32_t now)> taken, uint32_t now);

}  // namespace pes::platform
