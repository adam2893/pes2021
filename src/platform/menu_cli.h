// pes_host --menu: the original's main menu in a window, built from the player's own files, and the career behind it.
#pragma once
#include <string>

#include "menu_app.h"

namespace pes::platform {

struct MenuProgram {
  std::string data_dir;
  std::string saves_dir;          // the careers; the same as those of the typed commands
  std::string language;   // folder of the game's texts; empty: the one chosen in the settings
  long frames = -1;               // for checks without a person: closes after so many pictures
  std::string snapshot;           // the last picture as a BMP
  std::string mods_dir;           // the user's mods (vfs/mods.h)
  decltype(MenuApp::Options::show_match) show_match = nullptr;   // MenuApp::Options
};
int run_menu(const MenuProgram& p);   // the program's exit code

}  // namespace pes::platform
