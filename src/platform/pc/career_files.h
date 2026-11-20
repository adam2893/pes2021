// Installed-data inputs of a new Master League career, shared by the constructor stages (src/platform/pc/career_budgets.h, the K1 player
// build): the ranked clubs (record order, ranking from the files, rank byte, tier, preset transfer budget, PlayerAssignment roster) and the
// player records with their file club. Only reads; the logic is in src/game/ml.
#pragma once
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "ml/career_budgets.h"
#include "ml/career_players.h"
#include "vfs/vfs.h"

namespace pes::platform {

// Every ranked club (ml_club_records order, club ranking built from the files), keyed by Team.bin id. Empty on unreadable data.
std::map<uint32_t, pes::ml::CareerClub> career_clubs(const pes::vfs::Vfs& vfs, const std::string& exe);

// The player records a new career starts from, in the record order the game uses for the club players: the clubs of `clubs` in record
// order, each roster in PlayerAssignment's squad order, then every other record in Player.bin order. Records on PlayerDeleteList.bin are
// left out. `clubs` from career_clubs; `club_order` its record order (ml_club_records). Empty when the rating tables are unreadable.
std::vector<pes::ml::PlayerFile> career_player_files(const pes::vfs::Vfs& vfs, const std::string& exe, const std::map<uint32_t, pes::ml::CareerClub>& clubs,
                                                     const std::vector<uint32_t>& club_order);

}  // namespace pes::platform
