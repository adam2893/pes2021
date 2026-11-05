// Headless continental group draw (host glue): rebuilds the draw inputs from the mounted game data and
// replays the draws of a capture file.
#pragma once
#include <string>

namespace pes::platform {

// records_path: club_ranking fixture (RECORD lines give the team-record order). Returns 0 iff every DRAW in the capture is reproduced (IN list, xorshift state at the first Random_Percent99 draw).
int run_groups(const std::string& data_dir, const std::string& capture_path, const std::string& records_path);

}  // namespace pes::platform
