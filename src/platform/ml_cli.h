// Headless Master League day driver (host glue): runs n days from an EditData dump with a fixed seed.
#pragma once
#include <string>

namespace pes::platform {

// Prints one DayReport summary per day. Returns 0 on success, 2 on unreadable input.
int run_ml_days(const std::string& data_dir, const std::string& dump_path, int days);

}  // namespace pes::platform
