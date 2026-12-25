// The portable match engine without a window: one kick, or one player who is steered.
#pragma once
#include <string>

namespace pes::platform {

// Lines of the file: a word and its values, # starts a comment. docs/me/kick-example.txt has all words. Prints one line per frame.
// Returns 0 when the kick was played.
int run_kick(const std::string& data_dir, const std::string& kick_path);

// One player on an empty pitch, steered by the buttons and sticks that a text file gives by frame (docs/me/control-example.txt has all words).
// Prints one line per frame. Returns 0 when all frames were played.
int run_control(const std::string& data_dir, const std::string& control_path);

}  // namespace pes::platform
