// The career in a terminal: typed commands in, text out. No window, no SDL.
#pragma once
#include <cstdint>
#include <string>

namespace pes::platform {

struct CareerProgram {
  std::string data_dir;            // the game's Data folder
  std::string saves_dir;           // where the slots lie
  std::string mods_dir;            // the user's mods (vfs/mods.h); empty or not there: none
  std::string script;              // commands from this file instead of the terminal; empty: the terminal
  std::string language = "eng";    // folder of the game's texts
  bool editing = true;             // arrow keys, history and Tab when typed in a terminal (line_input.h); a script never uses them
  bool log = true;                 // typed sessions write a log beside the saves that --script can repeat (session_log.h)
};

// Returns the program's exit code: 0, 1 when the game's files cannot be used, 2 when a `check` of the script failed.
int run_career(const CareerProgram& p);

}  // namespace pes::platform
