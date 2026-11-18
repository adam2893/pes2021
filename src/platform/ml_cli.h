// Headless Master League driver (host glue): n day steps from an EditData dump with a fixed seed, through the production season driver
// (ml/season_run.h run_until: the 1 July switch, build and summer window included).
#pragma once
#include <string>

namespace pes::platform {

// Prints one DayReport summary per day step and one line per season switch; `days` counts run_day calls. Returns 0 on success, 2 on unreadable input.
int run_ml_days(const std::string& data_dir, const std::string& dump_path, int days);

}  // namespace pes::platform
