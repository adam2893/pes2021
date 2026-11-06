// Headless continental group draw (host glue): rebuilds the draw inputs from the mounted game data and
// replays the draws of a capture file.
#pragma once
#include <string>

namespace pes::platform {

// records_path: club_ranking fixture (RECORD lines give the team-record order). Returns 0 iff every DRAW in the capture is reproduced (IN list, xorshift state at the first Random_Percent99 draw).
int run_groups(const std::string& data_dir, const std::string& capture_path, const std::string& records_path);
// Headless knockout pairing (regs 4 and 6) from a KOIN/KOOUT capture; 0 when every draw matches.
int run_knockouts(const std::string& data_dir, const std::string& capture_path);
// Headless Libertadores and AFC draws (regs 8, 15, 9) from a STATE/IN/OUT capture; 0 when lists and states match.
int run_continental(const std::string& data_dir, const std::string& capture_path, const std::string& records_path);

}  // namespace pes::platform
