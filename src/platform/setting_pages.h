// The pages of "System Settings" that are rows of words and bars: cameras, match screen, audio, game speed, brightness, video, vibration, official
// competition. What they say and how far they go stands in menu/system_settings.h; what is changed counts at once, as in the original.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "menu/system_settings.h"
#include "menu_pages.h"

namespace pes::platform {

void open_setting_page(Pages& pages, menu::SystemSettings& settings, menu::SettingPage page, uint32_t now);   // `settings` outlives the page
void open_first_brightness(Pages& pages, menu::SystemSettings& settings, std::function<void(uint32_t now)> done, uint32_t now);   // of the first start, with a button to go on
void open_themes(Pages& pages, menu::SystemSettings& settings, const std::function<std::string(uint32_t team)>& name, uint32_t now);

}  // namespace pes::platform
