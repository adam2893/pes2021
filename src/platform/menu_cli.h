// pes_host --menu: the original's main menu in a window, built from the player's own files.
#pragma once
#include <string>

namespace pes::platform {

struct MenuProgram {
  std::string data_dir;
  std::string language = "eng";   // folder of the game's texts
  long frames = -1;               // for checks without a person: closes after so many pictures
  std::string snapshot;           // the last picture as a BMP
};
int run_menu(const MenuProgram& p);   // the program's exit code

}  // namespace pes::platform
