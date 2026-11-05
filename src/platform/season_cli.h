// Headless Master League season-build draw chain (host glue): runs a season file against the mounted game data.
#pragma once
#include <string>

namespace pes::platform {

// Returns 0 iff every EXPECT list matches. keys_path empty: team_keys_2026-11-05.txt next to season_path.
int run_season(const std::string& data_dir, const std::string& season_path, const std::string& keys_path);

}  // namespace pes::platform
