// The user club's starting budgets of a new Master League career computed from the installed game files: Player.bin, Team.bin,
// PlayerAssignment.bin, CompetitionEntry.bin (club order and ranking) and the pinned exe (rating tables, budget level factors).
// The logic is ml::career_starting_budgets (src/game/ml/career_budgets.h); this only reads the inputs.
#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "ml/career_budgets.h"
#include "ml/initial_budgets.h"
#include "vfs/vfs.h"

namespace pes::platform {

// team_id: Team.bin id of the user club; squad: ml::budget_squad of the setup's World (player ids); level: the budget option byte
// (EditData +0x1789487, 0..4). Empty when the exe is not the pinned one or a file is missing.
// setup_clubs / file_clubs: the clubs (rank, rank byte, tier, preset) and the players' file clubs (player id -> Team.bin id) as the
// setup leaves them (the constructor's: the club ranking over the rebuilt squads, the Original Lineup user record's reset, the
// rebuilt squads' file clubs); when not given, both are derived from the files (career_clubs and the PlayerAssignment rosters).
std::optional<pes::ml::InitialBudgets> career_budgets_from_files(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t team_id,
                                                                 const std::vector<uint32_t>& squad, int level,
                                                                 const std::map<uint32_t, pes::ml::CareerClub>* setup_clubs = nullptr,
                                                                 const std::map<uint32_t, uint32_t>* file_clubs = nullptr);

}  // namespace pes::platform
