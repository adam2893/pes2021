// Installed-data inputs of a new Master League career, shared by the constructor stages (src/platform/pc/career_budgets.h, the K1 player
// build, the K2 team build): the ranked clubs (record order, ranking from the files, rank byte, tier, preset transfer budget, PlayerAssignment
// roster), the team inputs and the player records with their file club. Only reads; the logic is in src/game/ml.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "ml/career_budgets.h"
#include "ml/creation_job.h"
#include "ml/career_players.h"
#include "ml/career_teams.h"
#include "ml/regulation_table.h"
#include "vfs/vfs.h"

namespace pes::platform {

// Every ranked club (ml_club_records order, club ranking built from the files), keyed by Team.bin id. Empty on unreadable data.
std::map<uint32_t, pes::ml::CareerClub> career_clubs(const pes::vfs::Vfs& vfs, const std::string& exe);
// The club ranking (rank, rank byte) of `clubs` rebuilt over the setup's rosters (Team.bin id -> player ids). The game ranks the squads
// after RebuildFromList's start-type step: probe 62 (Original Lineup) has the user club at rank 510 with its new squad, the clubs it
// passed one rank higher. Over the file rosters it is career_clubs' ranking.
void rank_career_clubs(std::map<uint32_t, pes::ml::CareerClub>& clubs, const pes::vfs::Vfs& vfs, const std::string& exe,
                       const std::map<uint32_t, std::vector<uint32_t>>& rosters);

struct CareerTeamFiles {
  std::vector<pes::ml::TeamFile> clubs;   // ml_club_records order, with rank and rank byte from `clubs`
  std::vector<pes::ml::TeamFile> others;  // the other ML teams (nations, special sides), Team.bin order
  std::set<int> league_keys;              // entry-table keys holding a league-type regulation (club_slot)
  std::vector<uint32_t> record_order;     // Team.bin ids in the team record order ml::build_teams gives
  std::map<int, std::vector<uint32_t>> key_teams;  // entry-table key -> Team.bin ids, every Team.bin team, first-listed order
  std::map<uint32_t, int> team_class;              // Team.bin id -> class (TeamFile::cls), every Team.bin team
};

// The team inputs of a new career. Entry-table keys per team (the creation's table at EditData +0xD0BD04, built here from files):
// each kick-off table row (Competition_KickoffConfig_Table, exe) gives a regulation its key; the regulation's competition
// (CompetitionRegulation.bin) lists its clubs (CompetitionEntry.bin). Team.bin category 2, 6 and 7 add keys 69, 73 and 75; a nation adds
// its confederation key (Country.bin byte 5: UEFA 0, CAF 1, CONCACAF 2, CONMEBOL 3, AFC and OFC 4). A key is a league key when one of
// its regulations is of a league type in the live regulation table (ml::build_regulation_table). fidelity: probable (659 of 659 slots
// on four dumps). Empty clubs on
// unreadable data.
CareerTeamFiles career_team_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs);

// The entry-table part of career_team_files (key_teams, league_keys, team_class); the other fields stay empty. Empty on unreadable data.
CareerTeamFiles career_entry_table(const pes::vfs::Vfs& vfs, const std::string& exe);

// The load-time regulation table (ml::build_regulation_table over CompetitionRegulation, Competition, CompetitionKind and
// CompetitionEntry.bin with the exe's regulation rules).
// The Master League coach pool FUN_140FA9350 picks from (ml/creation_job.h): SpecialPlayerAssignment kinds 9 then 8, each in id order,
// with their Player.bin ages.
pes::ml::CoachPool career_coach_pool(const pes::vfs::Vfs& vfs);

std::vector<pes::ml::Regulation> career_load_regulations(const pes::vfs::Vfs& vfs, const std::string& exe);

// The stadium ids Stadium_BuildAvailableSet (0x1414FEB50) reads from common/etc/data_st_list.bin: bits 0-15 of each u32 entry (the
// four flag nibbles are not used by the availability test). nullopt when the file is absent.
std::optional<std::set<uint16_t>> stadium_list(const pes::vfs::Vfs& vfs);

// Team.bin id -> formation positions (ml::formation_positions over Tactics.bin and TacticsFormation.bin). Empty when a table is absent.
std::map<uint32_t, std::array<uint8_t, 11>> career_formation_positions(const pes::vfs::Vfs& vfs);

// Team.bin id -> (PlayerAssignment roster in squad order, the first captain-flagged player id or 0), for every team of the file (career_clubs
// keeps only the ranked clubs). The national squad pick starts from the load's captain index (ml/national_squads.h).
std::map<uint32_t, std::pair<std::vector<uint32_t>, uint32_t>> career_assignments(const pes::vfs::Vfs& vfs);

// The user-club inputs of the player collection (ml::PopulationInput::special_state and newface_region), from ml::user_region
// (construct_world). The defaults are an English user club's (region 1, newface list 0), for callers that construct an Arsenal career.
struct CareerUser {
  int league_region = 1;
  int newface_region = 0;
  bool own_fake_slots = true;    // EditData +0x1789466 (CareerSettings)
  uint32_t skip_team = 0x3FFFF;  // EditData +0x1789468: 0x3FFFF (none) in every Club Team Lineup capture (Original Lineup, K9)
};

// The player records a new career holds, in record order, each with the state nibble the setup gives it (ml::creation_population over
// the files: PlayerAssignment rosters, `teams.record_order` and classes, the extra-team keys and newface lists of read_creation_tables,
// SpecialPlayerAssignment.bin, PlayerDeleteList.bin). A player's file club is the first club of `clubs` (career_clubs) in record order
// whose roster lists him. Empty when the rating tables or the creation tables are unreadable.
std::vector<pes::ml::PlayerFile> career_player_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                                     const CareerTeamFiles& teams, const CareerUser& user = {});

}  // namespace pes::platform
