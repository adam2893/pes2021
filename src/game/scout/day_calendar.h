// The calendar queries the CPU agents make over the day table: Calendar_EventPassedThisSeason (0x141576A20), Calendar_EventStartedThisSeason
// (0x141576FA0) and the window test FUN_141571AE0. Moved out of the club pass (club_pass.cpp) so the layer processes share it.
// fidelity: exact on probes 42, 45, 48 and 62 (the club pass's use); the in-season table is built as club_pass.cpp's comments say.
#pragma once
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "ml/ml_day.h"

namespace pes::scout {

class DayCalendar {
 public:
  // creation: the slots as the creation fill left them; otherwise (an in-season day) the slots of today's season. Unreadable cases are
  // appended to `issues` (once).
  DayCalendar(const ml::World& w, bool creation, std::vector<std::string>& issues);

  bool passed(int type, uint32_t d) const { return event_by(type, d, false); }   // FUN_141576A20
  bool started(int type, uint32_t d) const { return event_by(type, d, true); }   // FUN_141576FA0
  bool window_open(uint32_t d) const {                                             // FUN_141571AE0
    return (started(3, d) && !passed(5, d)) || (started(6, d) && !passed(8, d));
  }
  // Calendar_SeasonEndOf (thunk 0x1415764B0 -> relocated ordinary body 0x144B1FC90): the day before the first of the season month in the
  // year after d's season start.
  uint32_t season_end(uint32_t d) const { return season_of(d).second; }

 private:
  struct Slot { int type; uint32_t date; };
  int season_month_ = 0;
  std::vector<Slot> slots_;
  std::pair<uint32_t, uint32_t> season_of(uint32_t d) const;
  bool event_by(int type, uint32_t d, bool inclusive) const;
};

// Calendar_NextContractWindowEnd (FUN_14156F080, events 5 and 8) / Calendar_NextWindowStart (FUN_14156F330, events 3 and 6) over the
// World's first event dates (World::event_first, Date_FromMonthDay): the next of the two dates in d's year (day clamped to the month,
// 0 -> 1), else the earlier one's raw month and day a year on. A missing event is reported and read as 1 January 2020 (the club pass's
// historical behaviour; moved here unchanged from club_pass.cpp so the user offer shares it).
uint32_t next_event_pair(const ml::World& w, int ev_a, int ev_b, uint32_t d, std::vector<std::string>& issues);

// Transfer_FeeWaived (FUN_141574E90): the fee is waived (0) when the player has no contract to sell (state nibble above 1 and not 6) or
// it ends within a year with fewer than two window starts before its end (one more when the window is open today). Moved unchanged from
// the club pass; shared by it and the user's offer draft (ml/user_offer.h).
bool transfer_fee_waived(const ml::World& w, const DayCalendar& cal, uint32_t player, uint32_t today, std::vector<std::string>& issues);

}  // namespace pes::scout
