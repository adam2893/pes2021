// Team rating keys computed from the mounted game data (Player.bin, PlayerAssignment.bin, exe tables).
#pragma once
#include <cstdint>
#include <map>
#include <vector>
#include <string>

#include "vfs/vfs.h"

namespace pes::platform {

// team id -> key. Rosters are all PlayerAssignment rows of the team. Throws on unreadable data.
// ml_date 0: rosters are the file rows. Else (YYYYMMDD) rosters are the new-Master-League squads (loans loaded, expired ones returned).
// over_cap, if given, receives the number of teams with more than 40 rows.
std::map<uint32_t, uint8_t> compute_team_keys(const pes::vfs::Vfs& vfs, const std::string& exe, size_t* over_cap = nullptr, uint32_t ml_date = 0);

// team id -> club strength (Team_ComputeStrength) over the file rosters (PlayerAssignment.bin). Throws on unreadable data.
std::map<uint32_t, uint32_t> compute_club_strengths(const pes::vfs::Vfs& vfs, const std::string& exe);

// ML team-record order of the clubs (record index = position; national teams follow and are not built), from
// Team.bin and CompetitionEntry.bin: 26 league lists in slot order, other European clubs (category 2) by name,
// Libertadores entries, other South American clubs (category 6) by name, AFC entries in file order, category 7.
// fidelity: equals the 555 club records of three new-ML dumps (probes 21 to 23); rule inferred, not read.
std::vector<uint32_t> ml_club_records(const pes::vfs::Vfs& vfs);

// True for a Team.bin id the Master League builds a record for (659 of the 669 Team.bin records; the 10 others are absent from every
// ML dump read).
bool is_ml_team(uint32_t team_id);

}  // namespace pes::platform
