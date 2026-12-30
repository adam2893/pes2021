// The Master League day table's event slots as the game holds them: the one authoritative calendar (World::calendar), its dated queries
// and its refill. Calendar correction, session 123 (docs/calendar-refill-proposal-2026-12-13.md; notes t7/a7 "Session 123: calendar
// reads"). Windows decompiles, PS4 twins agree (identity probable).
//
// The day table (EditData +0x16038A8) has 365 rows of 0x2C4 bytes; each row holds 18 event slots at +0x234 {u16 type, u16 param, u32
// date}. Type 0x3F (or 0) is a free slot. The ML calendar has no 29 February (Date_ToDayIndex / the day-word advance sub_1413069C0:
// February is 28 days every year), so a row is the day index of World::day (day_of_year).
//
//   Calendar_DayHasEvent 0x141576950 (PS4 sub_1B6A6F0): today's row holds a slot of the type dated exactly that date.
//   Date_FromMonthDay 0x141575680: over all 365 rows the first matching slot of each row; the last matching row wins.
//   Calendar_FillEventSlots 0x1412E8480 (PS4 sub_17EAEA0): from the stored day word's row (dated today) to row 364, then rows 0 .. that
//     row - 1, the date one day later each row on the no-leap table; per row Calendar_PruneDaySlots (PS4 sub_17EA420), the 0xFFE1 fix
//     (Date_InCurrentSeason), then the date's first 9 events (Calendar_EventsForDate) into the first free slot unless a slot already holds
//     the same type and date. Callers: the creation (Competition_MLSetup_BuildRankings), ML_DayStep_Outer on a day with event 1, and
//     ML_DayDriver when the day-word advance changes the year word.
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <vector>

#include "ml/ml_day.h"

namespace pes::ml {

constexpr uint16_t kCalendarFreeSlot = 0x3F;
constexpr size_t kCalendarRows = 365, kCalendarSlots = 18;

// The calendar row of a date (Date_ToDayIndex 0x1414C90F0): the 365-day index; 0 for a date whose month is not 1..12.
int calendar_row(uint32_t date);

// Calendar_DayHasEvent: the row of `date` holds a slot of `type` dated `date`. False when the World holds no calendar.
bool calendar_has_event(const World& w, int type, uint32_t date);
// The event types of `date` in slot order (the slots of its row dated `date`): the dated form of every "today's events" read.
std::vector<uint16_t> calendar_day_events(const World& w, uint32_t date);
// Date_FromMonthDay: the date of the type's slot (first slot of a row, last row holding it); nullopt when no slot holds it.
std::optional<uint32_t> calendar_event_date(const World& w, int type);
// calendar_event_date for every type the calendar holds (type -> date).
std::map<int, uint32_t> calendar_event_dates(const World& w);

// Calendar_PruneDaySlots for one row: a slot dated neither `today` nor invalid is freed (type 0x3F, param 0xFFFF, date invalid) when more
// than 365 days on the no-leap table lie between its date and today.
void calendar_prune_row(CalendarRow& row, uint32_t today);

// Calendar_FillEventSlots on the World's calendar from `today` (row = World::day, the stored day word). `user_class` / `own_fake_slots`:
// Calendar_EventsForDate's filters (calendar_fill.h). `season_month`: EditData +0x1789470 for Date_InCurrentSeason (the 0xFFE1 fix).
// A World without a calendar gets the 365 empty rows first.
void fill_calendar(World& w, const CompetitionTables& t, uint32_t today, int start_row, int user_class, bool own_fake_slots);

// The in-season refill (ML_DayStep_Outer on a calendar-event-1 day, ML_DayDriver at the year turn): fill_calendar from `today` with the
// World's user calendar class (the manager's club) and World::own_fake_slots; the start row is today's row (the stored day word the day
// advance keeps equal to it). A World without a calendar is left alone.
void calendar_refill(World& w, const CompetitionTables& t, uint32_t today);

// The manager has a club in a league with another season (0x1412E8110, by ML_DayDriver on the day of the move): the events only the other leagues' season
// has go, his new league's come, over all days of the season that contains today. Call it with the new club set. Without a club in a league nothing goes.
void calendar_new_club(World& w, const CompetitionTables& t);

// The ranks of a slot (CalendarSlot::param), the lowest of a day is the one shown: from kRankToday it shows only on its own day, from
// kRankFirstConditional only under the event's condition, kRankHidden never. A stop's event that has been shown gets kRankKept.
inline constexpr uint16_t kRankKept = 0xFFE1, kRankFirstConditional = 0xFFEB, kRankToday = 0xFFF5, kRankHidden = 0xFFFF;

// The days of the career's season that contains today.
struct SeasonDays {
  uint32_t first, next;   // the first day, and the first of the season after it
  explicit SeasonDays(const World& w);
  bool has(uint32_t date) const;
};

// The event a page shows on a day (Calendar_ChooseShownSlot 0x141516880, 0x14151EEE0); null: none.
const CalendarSlot* calendar_shown_slot(const World& w, uint32_t date);

// The manager leaves the stop: its shown event stays visible for the season (ML_DayStep_RefreshTodayEvents 0x141306BF0). Read by the pages only.
void calendar_keep_shown(World& w);

// Test and constructor helper: puts {type, param, date} into the first free slot of the date's row (no duplicate of type and date).
void calendar_add(World& w, int type, uint32_t date, uint16_t param = 0xFFFF);
// Test helper: frees every slot of `type`.
void calendar_remove_type(World& w, int type);

}  // namespace pes::ml
