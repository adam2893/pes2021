// Who takes part in a cup of the files that is played for itself (the mode Cup), and the draw: as the files have it with the people's teams put in
// (Competition_Cup_ListOfFiles 0x141556AB0), or drawn by lot (Competition_Entrants_PickForRegulation 0x141556200). The KONAMI Cup is in
// ml/competition_mode.h. Static reading of the game for Windows; the groups of the files and the shape of the draws agree with the original's pages.
#pragma once
#include <cstdint>
#include <map>
#include <vector>

#include "competition/filing.h"
#include "competition/league_order.h"
#include "ml/ml_day.h"
#include "ml/ml_tables.h"
#include "ml/regulation_table.h"

namespace pes::ml {

struct CupDraw {
  const World& files;                                   // as the files have it, with every league: the associations and the entry lists
  const MlTables& tables;
  const std::vector<Regulation>& load;
  const pes::competition::KickoffTable& kickoff;
  const std::map<int, std::vector<uint32_t>>& places;   // the teams of a group by their places in it (CompetitionEntry.bin), by the group's regulation
  int regulation = 0;                                   // the cup's first stage
  std::vector<uint32_t> people;
};

// The list of the first stage, group after group or by the places of the tree.
std::vector<uint32_t> cup_of_files(const CupDraw& c, pes::competition::Xorshift128& rng);
std::vector<uint32_t> cup_by_lot(const CupDraw& c, pes::competition::Xorshift128& rng);

// The European cup that begins without the third-placed clubs of the other one takes eight more into its knockout (0x14126BE60): the strongest clubs of
// the European leagues from the thirteenth on that are not in it.
std::vector<uint32_t> further_clubs(const CupDraw& c, const std::vector<uint32_t>& list);

}  // namespace pes::ml
