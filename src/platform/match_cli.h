// One kick of the portable match engine without a window: reads the kick from a text file and writes where the ball goes.
#pragma once
#include <string>

namespace pes::platform {

// Lines of the file: a word and its values, # starts a comment. docs/me/kick-example.txt has all words. Prints one line per frame.
// Returns 0 when the kick was played.
int run_kick(const std::string& data_dir, const std::string& kick_path);

}  // namespace pes::platform
