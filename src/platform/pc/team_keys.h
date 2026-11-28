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
// The same over given rosters (team id -> player ids, squad order; an id with no Player.bin record counts 0, as above).
std::map<uint32_t, uint32_t> compute_club_strengths(const pes::vfs::Vfs& vfs, const std::string& exe,
                                                    const std::map<uint32_t, std::vector<uint32_t>>& rosters);

// ML team-record order of the clubs (record index = position; national teams follow and are not built): ml::club_record_order over
// the setup's regulation lists (ml::build_creation_regulations on the load-time table and the entry table) and the extra-team keys
// of read_creation_tables. fidelity: read (Competition_MLSetup_MapTeam call order); equals the 555 club records of the probe 23 dump
// (club_ranking_test). `user`: the user club, mapped after the regulation lists when none holds it (ml::club_record_order); 0 = none.
// Empty on unreadable data.
std::vector<uint32_t> ml_club_records(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t user = 0);

// Every ML team record in MapTeam call order (Competition_MLSetup_BuildTeams, FINDINGS 2026-11-23 3A): ml::club_record_order over the 16
// keys of the +0x7C == 0x13 branch (the clubs, then the nation keys 0-4), then teams 4971 and 5129 (0x14126E60F / 0x14126E64E). The ids
// it holds are the teams the Master League builds (659 of the 669 Team.bin records on vanilla). Empty on unreadable data.
std::vector<uint32_t> ml_team_records(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t user = 0);

}  // namespace pes::platform
