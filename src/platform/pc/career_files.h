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

#include "menu/match_settings.h"
#include "menu/strips.h"
#include "ml/career_budgets.h"
#include "ml/creation_job.h"
#include "ml/career_players.h"
#include "ml/career_teams.h"
#include "ml/ml_tables.h"
#include "ml/regulation_table.h"
#include "scout/player_search.h"
#include "scout/scout_block.h"
#include "vfs/vfs.h"

namespace pes::platform {

// Every ranked club (ml_club_records order, club ranking built from the files), keyed by Team.bin id. Empty on unreadable data.
std::map<uint32_t, pes::ml::CareerClub> career_clubs(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t user = 0);
// The club ranking (rank, rank byte) of `clubs` rebuilt over the setup's rosters (Team.bin id -> player ids). The game ranks the squads
// after RebuildFromList's start-type step: probe 62 (Original Lineup) has the user club at rank 510 with its new squad, the clubs it
// passed one rank higher. Over the file rosters it is career_clubs' ranking.
void rank_career_clubs(std::map<uint32_t, pes::ml::CareerClub>& clubs, const pes::vfs::Vfs& vfs, const std::string& exe,
                       const std::map<uint32_t, std::vector<uint32_t>>& rosters, uint32_t user = 0);

struct CareerTeamFiles {
  std::vector<pes::ml::TeamFile> clubs;   // ml_club_records order, with rank and rank byte from `clubs`
  std::vector<pes::ml::TeamFile> others;  // the other ML teams (nations, special sides), Team.bin order
  std::set<int> league_keys;              // entry-table keys holding a league-type regulation (club_slot)
  std::vector<uint32_t> record_order;     // Team.bin ids in the team record order ml::build_teams gives
  std::vector<uint32_t> matches_only;     // teams no career holds but a match outside one offers; at the end of `others`, not in record_order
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
CareerTeamFiles career_team_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                   uint32_t user = 0, bool for_matches = false);   // for_matches: with matches_only

// The entry-table part of career_team_files (key_teams, league_keys, team_class); the other fields stay empty. Empty on unreadable data.
CareerTeamFiles career_entry_table(const pes::vfs::Vfs& vfs, const std::string& exe);

// The load-time regulation table (ml::build_regulation_table over CompetitionRegulation, Competition, CompetitionKind and
// CompetitionEntry.bin with the exe's regulation rules).
// The Master League coach pool FUN_140FA9350 picks from (ml/creation_job.h): SpecialPlayerAssignment kinds 9 then 8, each in id order,
// with their Player.bin ages.
pes::ml::CoachPool career_coach_pool(const pes::vfs::Vfs& vfs);

// The country regions the scout step reads (Country.bin byte 4), into `out`; equal to the EditData country table of a dump (scout_day_test).
void read_scout_countries(const pes::vfs::Vfs& vfs, pes::scout::ScoutTables& out);
// The fields of every player of Player.bin that a career never changes (ml::DevelopmentTables::fixed_fields).
void read_fixed_fields(const pes::vfs::Vfs& vfs, pes::ml::DevelopmentTables& out);
std::vector<pes::ml::Regulation> career_load_regulations(const pes::vfs::Vfs& vfs, const std::string& exe);

// The stadium ids Stadium_BuildAvailableSet (0x1414FEB50) reads from common/etc/data_st_list.bin: bits 0-15 of each u32 entry (the
// four flag nibbles are not used by the availability test). nullopt when the file is absent.
std::optional<std::set<uint16_t>> stadium_list(const pes::vfs::Vfs& vfs);

// What a match outside a career can choose from (menu/match_lists.h). Empty when a file is absent.
// `european`: in a match of the European championship.
std::vector<pes::menu::Ground> all_grounds(const pes::vfs::Vfs& vfs);
void read_ground_weather(const pes::vfs::Vfs& vfs, pes::ml::WeatherTables& t);   // its `roofed` and `snow`
std::vector<pes::menu::Ground> friendly_grounds(const pes::vfs::Vfs& vfs, bool european = false);
std::vector<pes::menu::Ball> friendly_balls(const pes::vfs::Vfs& vfs, bool european = false);
std::map<uint32_t, std::vector<pes::menu::Strip>> team_strips(const pes::vfs::Vfs& vfs);

// Team.bin id -> the tactics blocks of its coach (ml::load_tactics over Tactics.bin, TacticsFormation.bin and the exe's options). Empty when a table is absent.
std::map<uint32_t, pes::team::TacticBlocks> career_tactics(const pes::vfs::Vfs& vfs, const std::string& exe);

// Coach.bin id -> the Team.bin id he coaches in the files (Team.bin; the first of several).
std::map<uint32_t, uint32_t> teams_of_coaches(const pes::vfs::Vfs& vfs);

// PlayerAssignment.bin by Team.bin id, for every team of the file (career_clubs keeps only the ranked clubs).
struct FileSquad {
  std::vector<uint32_t> roster;  // player ids in squad order
  std::vector<uint16_t> shirts;  // their numbers
  uint8_t captain = 0xFF;        // the index in it of the first row with the flag; so the six set-piece takers
  std::array<uint8_t, 6> takers{0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
};
std::map<uint32_t, FileSquad> career_assignments(const pes::vfs::Vfs& vfs);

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

// The team-record fields the creation-day club pass reads (ml::TeamSearchFields), one per team of `w` in record order, as
// Pesdb_LoadTeams loads them from Team.bin and the setup leaves them (mapped bit by bit against the MLSetup_Run-entry and -return dumps of
// probe 62c: 669 of 669 teams for every field; the loader's setters are not read):
//   +0x63C: bits 5-8 <- record bits 571-574 (the tier), 9-13 <- 640-644, 15-19 <- 646-650, 25-26 <- 659-660, 27-28 <- 667-668,
//           29-30 <- 661-662; the other bits 0;
//   +0x648: the record dword +0x38, low 23 bits;
//   +0x664: three 9-bit fields at record bits 544, 530 and 553 (0 -> 0xFFFF);
//   +0x658: record dwords +0x2C and +0x24 as Team.bin ids (the third entry none), +0x684: dwords +0x1C, +0x30 and +0x28; FUN_141269EF0
//           turns each id into the handle of the career's team with it (none when it has no team), and copies the +0x658 triple to
//           +0x678 (equal on all 659 teams at MLSetup_Run's return);
//   +0x630: none; +0x598: -1 (every record);
//   Original Lineup: the user club's record as FUN_141269EF0 resets it (+0x63C = (old & 0xA8000000) | 0x28000000, +0x648 = 0, every
//   field of +0x658..+0x68C none).
// Teams without a Team.bin record keep the defaults.
std::vector<pes::ml::TeamSearchFields> career_team_pass_fields(const pes::vfs::Vfs& vfs, const pes::ml::World& w, bool original_lineup);

}  // namespace pes::platform
