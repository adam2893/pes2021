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

 private:
  struct Slot { int type; uint32_t date; };
  int season_month_ = 0;
  std::vector<Slot> slots_;
  std::pair<uint32_t, uint32_t> season_of(uint32_t d) const;
  bool event_by(int type, uint32_t d, bool inclusive) const;
};

}  // namespace pes::scout
