// Team rating keys computed from the mounted game data (Player.bin, PlayerAssignment.bin, exe tables).
#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "vfs/vfs.h"

namespace pes::platform {

// team id -> key. Rosters are all PlayerAssignment rows of the team. Throws on unreadable data.
// over_cap, if given, receives the number of teams with more than 40 rows.
std::map<uint32_t, uint8_t> compute_team_keys(const pes::vfs::Vfs& vfs, const std::string& exe, size_t* over_cap = nullptr);

}  // namespace pes::platform
