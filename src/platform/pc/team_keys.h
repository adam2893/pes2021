// Team rating keys computed from the mounted game data (Player.bin, PlayerAssignment.bin, exe tables).
#pragma once
#include <cstdint>
#include <map>
#include <string>

#include "vfs/vfs.h"

namespace pes::platform {

// team id -> key. Rosters are all PlayerAssignment rows of the team. Throws on unreadable data.
// ml_date 0: rosters are the file rows. Else (YYYYMMDD) rosters are the new-Master-League squads (loans loaded, expired ones returned).
// over_cap, if given, receives the number of teams with more than 40 rows.
std::map<uint32_t, uint8_t> compute_team_keys(const pes::vfs::Vfs& vfs, const std::string& exe, size_t* over_cap = nullptr, uint32_t ml_date = 0);

// team id -> club strength (Team_ComputeStrength) over the file rosters (PlayerAssignment.bin). Throws on unreadable data.
std::map<uint32_t, uint32_t> compute_club_strengths(const pes::vfs::Vfs& vfs, const std::string& exe);

}  // namespace pes::platform
