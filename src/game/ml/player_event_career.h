#pragma once
// What the daily player events (ml/player_event.h) ask of the career on one day: the conditions the game reads from the tracker, the user's league
// and his squad, and which waiting interests end. fidelity: read from the Windows binary (static); types 8, 9, 13, 18, 19 also on captured days.
// Types 11 and 12 (the best scorer, the best at assists) hold for nobody: the game looks for rank 0 in tables whose ranks begin at 1
// (0x140F5F100, 0x140F5F240; no such row in 9,600 captured tables).
// Not held: the debug parameter 71 that lets one named player's interest mature at once (0x140F62A00).

#include <cstdint>
#include <set>

#include "ml/ml_day.h"

namespace pes::ml {

class CareerEventConditions {
 public:
  CareerEventConditions(const World& w, const MlTables& t, uint32_t date);
  bool league_complete() const { return league_complete_; }
  bool member(int type, uint32_t player) const;  // PlayerEventHooks::manager

 private:
  bool contract_runs_on(uint32_t player) const;
  bool at_the_club_he_came_from(uint32_t player) const;
  const World& w_;
  ManagerLists lists_;
  bool window_ = false;  // January, July or August
  bool league_complete_ = false, relegated_ = false;
  std::set<uint32_t> eleven_;  // the league's eleven of the season
  uint32_t contract_bound_;    // a day before the window after the next window's end
};

// 0x140F2F5A8, before a player's events: 1 = passed over (the manager has refused to renew his contract), 2 = also the interest in him ends
// (the manager refuses all offers for him).
int event_tracker_gate(const World& w, uint32_t player);

// UserClub_TrackerHoldsPlayer (0x140EE9BB0) as the events ask it: he is offered in exchange in the last or the previous club offer of a slot of
// tracker list 0 (a player of the squad) or 1 (another).
bool in_exchange_talks(const World& w, uint32_t player);

// MLMode_PendingEvents_Cleanup (0x140F30850): an interest that has led to an offer ends with the talks about it.
bool offer_talks_over(const World& w, uint32_t player);

}  // namespace pes::ml
