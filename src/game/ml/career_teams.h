// Constructor stage K2 (docs/ml-constructor-plan-2026-11-20.md): the 659 team records of a new Master League career, built from
// installed-data inputs. Pure logic on plain data; src/platform/pc/career_files.h reads the inputs. Nothing here draws.
//
// Checked against the probe 52 creation boundary (Arsenal, 1 July 2020; tests/game/career_teams_test.cpp): record order and handles
// (team id << 14 | record index), the club slot (+0x41C, `kind`), the national flag, country, tier, stadium and parent. Rosters
// (K3) and formations (K4) are left empty and named in BuiltTeams::provisional. non_club follows the team class (TeamFile::cls, K3).
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

constexpr int kNoSlot = 0x7B;  // 123: a team in no entry list (the special sides); is_club_team() and the weekly roll skip it

// The club slot the creation writes to team +0x41C (Competition_MLSetup_MapTeam 0x141266490 through 0x141263B40):
// `keys` are the entry-table keys (EditData +0xD0BD04, keys below 0x7B) whose lists hold the team, ascending. Each is remapped:
// 16 -> 69 and 17 -> 73 unless `own_fake_slots` (EditData +0x1789466, 1 in every dump read), 26/27/28/67/74 -> 73, 30 -> 70,
// 71 -> 69, 76 to 80 -> dropped, others kept. Then (0x14125FE50) the first value that is a league slot (a key holding a regulation
// whose type passes 0x1414CF750's league test), else the first pool slot 69, 70 or 73, else the first value; no value -> 123.
// fidelity: probable (decompile read; 659 of 659 teams on four dumps with keys built from the files).
int club_slot(const std::vector<int>& keys, const std::set<int>& league_keys, bool own_fake_slots = true);

struct TeamFile {  // one Team.bin record as the creation reads it
  uint32_t id = 0;
  std::string name;        // English name (+0x170); orders the nations
  bool national = false;   // Team.bin bit 671
  int cls = 0;             // team record +0x420 bits 26-28: 1 nation (bit 671), 2 World Selection (Team.bin bit 669), 0 otherwise
  int country = 0;
  bool pool_first = false; // Team.bin bit 675 -> team record +0x420 bit 25 (Pesdb_LoadTeams, read 2026-11-22)
  int tier = 0;
  int stadium = 0;         // Team.bin u16 at 0x3C
  uint32_t coach = 0;      // Team.bin +0
  bool favoured_coach = false;  // Team.bin bit 672
  std::vector<int> keys;   // entry-table keys listing the team, ascending (club_slot)
  uint32_t rank = 0;       // clubs: rank in the club ranking built from the files (1 = best), 0 = not ranked
  int rank_byte = 0;       // clubs: club_rank_byte of that rank
  uint32_t strength = 0;   // clubs: the strength the ranking sorted by
};

struct BuiltTeams {
  std::vector<Team> teams;           // record order
  std::set<std::string> provisional; // compare_worlds field names holding placeholders (pass to compare_worlds)
  std::vector<uint32_t> club_ranking;          // World::club_ranking: ranked club handles, best first
  std::vector<World::ClubRankPoints> club_rank_points;  // World::club_rank_points: base = current = the strength, no bonus (every record of the creation captures)
  std::map<uint32_t, int> club_rank_byte;      // World::club_rank_byte: handle -> rank byte
  std::vector<Coach> coaches;                  // World::coaches: one per team, then the manager's two; without the line-up of the club's coach he replaces
};

// `clubs`: the club records in their record order (platform::ml_club_records). `others`: every other ML team (nations and special
// sides) in Team.bin order. Record order: the clubs, then the nations by slot (their confederation, 0 to 4) and English name in
// byte order, then the remaining teams in the order given (probable: 659 of 659 handles on four dumps, two user clubs).
// Handles are team id << 14 | record index. `user_team` sets Team::user (0 = none).
// own_fake_slots: EditData +0x1789466, a creation setting the caller passes (platform::CareerSettings; every exe site only reads it, 1 in
// every vanilla dump).
BuiltTeams build_teams(const std::vector<TeamFile>& clubs, const std::vector<TeamFile>& others, const std::set<int>& league_keys,
                       uint32_t user_team, bool own_fake_slots = true, const std::set<uint16_t>* available_stadiums = nullptr);

// Pesdb_LoadTeams (0x1414F5120, read 2026-11-22): a team's stadium is the Team.bin stadium, with 0 and any id that fails
// Stadium_IsAvailable (0x1414FE9A0) becoming 0x1D. The available set is built by Stadium_BuildAvailableSet (0x1414FEB50) from
// common/etc/data_st_list.bin (probe 61, 2026-11-23): bits 0-15 of each u32 entry. nullptr skips the availability test (callers
// without the file).
int team_stadium(int file_stadium, const std::set<uint16_t>* available);

}  // namespace pes::ml
