// "General Settings": the last page before a career begins, and a page of the career itself.
#pragma once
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

}  // namespace pes::platform
