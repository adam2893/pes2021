// The user club's starting budgets of a new Master League career computed from the installed game files: Player.bin, Team.bin,
// PlayerAssignment.bin, CompetitionEntry.bin (club order and ranking) and the pinned exe (rating tables, budget level factors).
// The logic is ml::career_starting_budgets (src/game/ml/career_budgets.h); this only reads the inputs.
#pragma once
#include <cstdint>
#include <optional>
#include <string>

#include "ml/initial_budgets.h"
#include "vfs/vfs.h"

namespace pes::platform {

// team_id: Team.bin id of the user club; start_date: YYYYMMDD of the career's first day (1 July or 1 January, by the club's
// league); level: the budget option byte (EditData +0x1789487, 0..4). Empty when the exe is not the pinned one or a file is
// missing.
std::optional<pes::ml::InitialBudgets> career_budgets_from_files(const pes::vfs::Vfs& vfs, const std::string& exe, uint32_t team_id,
                                                                 uint32_t start_date, int level);

}  // namespace pes::platform
