// "General Settings": the last page before a career begins, and a page of the career itself.
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>

#include "menu_pages.h"
#include "ml/general_settings.h"

namespace pes::platform {

// Before a career: everything can be changed, `changed` hears of it, and `begins` is what the button "OK" does.
// In a career there is no button and the first window and the currency stay as they are.
struct SettingsPageUse {
  std::function<void(const ml::GeneralSettings&)> changed;
  std::function<void(uint32_t now)> begins;                  // missing: in a career
};
void open_general_settings(Pages& pages, const ml::GeneralSettings& settings, SettingsPageUse use, uint32_t now);

// The same of the modes League and Cup, with rows of their own. Before the game begins everything can be changed; in it the number of people, the injuries and
// the fatigue stay.
struct ModeSettings {
  size_t people = 1, most_people = 1;
  bool league = false;                                       // a cup has no fatigue from match to match
  bool injuries = true, fatigue = false;
  ml::GeneralSettings general;                               // of these the level and the length of a match
};
struct ModeSettingsUse {
  std::function<void(const ModeSettings&)> changed;
  std::function<void(uint32_t now)> begins;                  // missing: in a game that has begun
};
void open_mode_settings(Pages& pages, ModeSettings settings, ModeSettingsUse use, uint32_t now);

}  // namespace pes::platform
