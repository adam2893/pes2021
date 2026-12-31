// What the original shows between two seasons: the clubs that change divisions, and what the new season is for the manager's club.
// Evidence: FINDINGS 2027-01-01 (the pages at the end of a season); captures of an English career's 30 June 2021.
#pragma once
#include <cstdint>
#include <optional>
#include <vector>

#include "ml/manager_view.h"
#include "ml/ml_tables.h"

namespace pes::ml::view {

// The league of a club and the one above or below it (0x1412ED3F0, 0x140AFE3F0, 0x140AFE780): the last clubs of the upper table from the top, and those that go
// up in the order of the lower one, four of each at most. None for a league that stands alone, and after a change of clubs while the league of the club that was
// left is still played.
struct DivisionExchange {
  int upper = -1, lower = -1;
  std::vector<uint32_t> down, up;
};
std::optional<DivisionExchange> division_exchange(const World& w, const CompetitionTables& t, uint32_t club);

// Both pages at once (the second 0x140B0E1B0). To be asked on the season's last day (calendar event 25), while its tables still stand.
struct SeasonTurn {
  std::optional<DivisionExchange> exchange;
  SeasonYears next;
  Outlook outlook = Outlook::none;   // of the club; nothing is said of a reserve side that goes down with its club
  int league = -1;                   // the one it goes to then
};
SeasonTurn season_turn(const World& w, const CompetitionTables& t, uint32_t club);

}  // namespace pes::ml::view
