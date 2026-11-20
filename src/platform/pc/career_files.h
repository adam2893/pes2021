// Installed-data inputs of a new Master League career, shared by the constructor stages (src/platform/pc/career_budgets.h, the K1 player
// build, the K2 team build): the ranked clubs (record order, ranking from the files, rank byte, tier, preset transfer budget, PlayerAssignment
// roster), the team inputs and the player records with their file club. Only reads; the logic is in src/game/ml.
#pragma once
#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/career_budgets.h"
#include "ml/career_players.h"
#include "ml/career_teams.h"
#include "vfs/vfs.h"

namespace pes::platform {

// Every ranked club (ml_club_records order, club ranking built from the files), keyed by Team.bin id. Empty on unreadable data.
std::map<uint32_t, pes::ml::CareerClub> career_clubs(const pes::vfs::Vfs& vfs, const std::string& exe);

// The player records a new career starts from, in the record order the game uses for the team players: the teams of `team_order` (Team.bin
// ids in team record order: CareerTeamFiles::record_order), each PlayerAssignment roster in squad order, then every other record in
// Player.bin order. Records on PlayerDeleteList.bin are left out. A player's file club is the first club of `clubs` (career_clubs) in
// that order whose roster lists him. Empty when the rating tables are unreadable.
std::vector<pes::ml::PlayerFile> career_player_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                                     const std::vector<uint32_t>& team_order);

struct CareerTeamFiles {
  std::vector<pes::ml::TeamFile> clubs;   // ml_club_records order, with rank and rank byte from `clubs`
  std::vector<pes::ml::TeamFile> others;  // the other ML teams (nations, special sides), Team.bin order
  std::set<int> league_keys;              // entry-table keys holding a league-type regulation (club_slot)
  std::vector<uint32_t> record_order;     // Team.bin ids in the team record order ml::build_teams gives
};

// The team inputs of a new career. Entry-table keys per team (the creation's table at EditData +0xD0BD04, built here from files):
// each kick-off table row (Competition_KickoffConfig_Table, exe) gives a regulation its key; the regulation's competition
// (CompetitionRegulation.bin) lists its clubs (CompetitionEntry.bin). Team.bin category 2, 6 and 7 add keys 69, 73 and 75; a nation adds
// its confederation key (Country.bin byte 5: UEFA 0, CAF 1, CONCACAF 2, CONMEBOL 3, AFC and OFC 4). A key is a league key when one of
// its regulations has CompetitionRegulation.bin bits 143-144 set. fidelity: probable (659 of 659 slots on four dumps). Empty clubs on
// unreadable data.
CareerTeamFiles career_team_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs);

}  // namespace pes::platform
