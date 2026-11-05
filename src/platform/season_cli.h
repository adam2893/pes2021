// Headless Master League season-build draw chain (host glue): runs a season file against the mounted game data.
#pragma once
#include <string>

namespace pes::platform {

// Returns 0 iff every EXPECT list matches. keys_path empty: team rating keys are computed from the game files
// (ML squads, ML date from the season file MLDATE line, default 20200801); else read from that capture file.
int run_season(const std::string& data_dir, const std::string& season_path, const std::string& keys_path);

}  // namespace pes::platform
