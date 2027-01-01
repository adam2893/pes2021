// What the main menu's "Settings" opens: "System Settings" with the language of the texts, and "Options". The rows are the original's; what this program
// does not have says so when it is taken.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "menu_pages.h"
#include "pc/languages.h"

namespace pes::platform {

struct SystemSettings {
  std::vector<TextLanguage> languages;                    // that can be chosen
  std::function<void(const std::string& folder)> speak;   // from now on the texts are in this one
};
void open_system_settings(Pages& pages, SystemSettings s, uint32_t now, bool languages = false);   // languages: with the list of the languages open
void open_options(Pages& pages, std::function<void(uint32_t now)> leave, uint32_t now);   // `leave`: back to the main menu, all that "Help" does here

}  // namespace pes::platform
