// What the main menu's "Settings" opens: "System Settings" and "Options". Every row leads to the page the original has for it.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "menu_pages.h"
#include "option_pages.h"
#include "pc/languages.h"

namespace pes::platform {

struct SettingsMenu {
  UserSettings user;
  std::vector<TextLanguage> languages;                    // that can be chosen
  std::function<void(const std::string& folder)> speak;   // from now on the texts are in this one
  std::function<std::string(uint32_t team)> club;         // its name in capitals
};
void open_system_settings(Pages& pages, SettingsMenu s, uint32_t now, bool languages = false);   // languages: with the list of the languages open
void open_options(Pages& pages, const UserSettings& user, std::function<void(uint32_t now)> leave, uint32_t now);   // `leave`: back to the main menu, all that "Help" does here
// The list of the languages at the first start: without boxes, and no way back.
void open_first_languages(Pages& pages, const std::vector<TextLanguage>& languages, std::function<void(const std::string& folder, uint32_t now)> taken, uint32_t now);

}  // namespace pes::platform
