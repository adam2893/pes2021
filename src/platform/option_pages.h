// What "Options" opens: the personal presets of the controls, the songs, the record against the computer, the credits, the version of the data, and the
// question before the settings are written. Most of them write the settings when they are left, as the original does.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "menu/system_settings.h"
#include "menu_pages.h"

namespace pes::platform {

// What the program keeps for its user, and the game's files a page reads by itself.
struct UserSettings {
  menu::SystemSettings& values;                                          // outlives the pages
  std::function<void()> write;
  std::function<std::vector<uint8_t>(const std::string& path)> read;   // throws if the file is not there
};

// An empty page to open below another one: when that is left, the settings are written, the original's window names the file, and then it closes too.
// done: in place of closing.
void open_saving(Pages& pages, const UserSettings& user, std::function<void(uint32_t now)> done = nullptr);
void save_now(Pages& pages, const UserSettings& user, uint32_t now);                                        // the same at once
void ask_to_save(Pages& pages, const UserSettings& user, uint32_t now);

void open_presets(Pages& pages, const UserSettings& user, uint32_t now);
void open_preset(Pages& pages, menu::SystemSettings& settings, size_t number, uint32_t now);                // one of them; `settings` outlives the page
std::string preset_name(const Pages& pages, const menu::SystemSettings& settings, size_t number);
void open_soundtrack(Pages& pages, const UserSettings& user, uint32_t now);
void open_com_record(Pages& pages, uint32_t now);
void open_credits(Pages& pages, const UserSettings& user, uint32_t now);
void open_data_version(Pages& pages, uint32_t now);

// "Command Configuration" of a preset. with_ok: of the first start, which goes on by a button under the rows; `done` is called for it.
void open_command_types(Pages& pages, menu::Preset& preset, bool with_ok, bool way_back, std::function<void(uint32_t now)> done, uint32_t now);

}  // namespace pes::platform
