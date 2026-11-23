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

// ML team-record order of the clubs (record index = position; national teams follow and are not built): ml::club_record_order over
// the setup's regulation lists (ml::build_creation_regulations on the load-time table and the entry table) and the extra-team keys
// of read_creation_tables. fidelity: read (Competition_MLSetup_MapTeam call order); equals the 555 club records of the probe 23 dump
// (club_ranking_test). Empty on unreadable data.
std::vector<uint32_t> ml_club_records(const pes::vfs::Vfs& vfs, const std::string& exe);

// True for a Team.bin id the Master League builds a record for (659 of the 669 Team.bin records; the 10 others are absent from every
// ML dump read).
bool is_ml_team(uint32_t team_id);

}  // namespace pes::platform
