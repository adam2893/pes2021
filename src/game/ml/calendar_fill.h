// Constructor stage K8: the calendar a new Master League career starts with (World::date, day, year, events, event_first), as
// Competition_MLSetup_BuildRankings (0x1412695B0) sets the creation date and runs Calendar_FillEventSlots (0x1412E8480) over the day
// table (EditData +0x16038A8: 365 rows, 18 event slots each). Read from the decompiles of both, Calendar_EventsForDate (0x141575A90),
// its static table (FUN_141575D40: 200 rows at 0x14298A9E0, CompetitionTables::calendar_events) and FUN_141543350.
//
// At creation the day table holds no event, so the fill's pruning (Calendar_PruneDaySlots) and its season-window fix of the 0xFFE1
// entries (FUN_141576670) have nothing to act on and are not modelled.
#pragma once
#include <cstdint>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

// The user league's region class Calendar_EventsForDate filters with: 1 by default; in game kinds 8 to 10, the zone
// (Competition_Country_Zone, CompetitionTables::area_zone) of the area of the first league-type regulation in table order whose team list holds
// the user club (FUN_141543350; area 0x1D when none, and the default 1 when the area is 0), and for zone 5: 1 unless the user league
// regulation is 99, then 0.
int user_calendar_class(const World& w, const CompetitionTables& t, uint32_t user_team);

// The events of one date (Calendar_EventsForDate): every table row of the date's month and day whose class is 4 or
// `user_class`, filtered by the setup flags (own_fake_slots: EditData +0x1789466), and in years with (year & 3) == 1 without types 0x15
// and 0x16 in May and June. The mode League has none of the rows marked for the career alone (flag8: the transfer windows and the like), and the KONAMI
// League or a league of several people none of the types 0x21 to 0x28 (the lists of entrants of the continental cups). Sorted by the row's value (MSVC std::sort; at most 32 rows is its stable insertion sort).
std::vector<CompetitionTables::CalendarEvent> events_for_date(const CompetitionTables& t, uint32_t date, int user_class, bool own_fake_slots,
                                                              const World::Mode& mode = {});

// The creation date and the fill. `august`: Calendar_IsAugustStart for the user league (creation_contract_setup): the date is 1 July 2020
// (day 181) when true, else 1 January 2020 (day 0, the day index the setup finds). The fill walks the 365 rows from today's to the last,
// then from the first to today's, the date one day later each row, and puts each date's first 9 events into the row's free slots.
// World::events keeps the types of the current year per day (as the dump loader), World::event_first the date of each type's first slot
// in row order (Date_FromMonthDay).
void fill_creation_calendar(World& w, const CompetitionTables& t, bool august, int user_class, bool own_fake_slots);

}  // namespace pes::ml
