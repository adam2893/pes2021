#include "ml/calendar.h"

#include <algorithm>
#include <cstdlib>

#include "ml/calendar_fill.h"
#include "ml/date.h"

namespace pes::ml {
namespace {

constexpr uint16_t kSeasonFixParam = 0xFFE1;  // slots whose date must stay in the current season (FillEventSlots' fix)

bool is_free(const CalendarSlot& s) { return s.type == kCalendarFreeSlot || s.type == 0; }

// One day forward on the no-leap month table (the game's date step: sub_140B00730 / sub_140B025E0).
uint32_t next_day(uint32_t d) {
  int y = date_year(d), m = date_month(d), dd = date_day(d);
  if (dd < month_length(m)) return make_date(y, m, dd + 1);
  if (++m > 12) { m = 1; ++y; }
  return make_date(y, m, 1);
}
uint32_t prev_day(uint32_t d) {
  int y = date_year(d), m = date_month(d), dd = date_day(d);
  if (dd > 1) return make_date(y, m, dd - 1);
  if (--m < 1) { m = 12; --y; }
  return make_date(y, m, month_length(m));
}

// Date_InCurrentSeason 0x141576670 with the reference date today: the season starting on day 1 of month `season_month` of today's
// season (the year before when today's month is earlier) up to the day before the same date a year on.
bool in_current_season(uint32_t date, uint32_t today, int season_month) {
  if (is_invalid_date(date)) return false;
  const int sm = std::clamp(season_month, 1, 12);
  const int y = date_year(today) - (date_month(today) < sm ? 1 : 0);
  const uint32_t start = make_date(y, sm, 1), end = prev_day(make_date(y + 1, sm, 1));
  return !date_before(date, start) && !date_before(end, date);
}

}  // namespace

int calendar_row(uint32_t date) {
  const int m = date_month(date);
  if (m < 1 || m > 12) return 0;
  return day_of_year(date);  // 365-day years (date.cpp): the Date_MonthTable index
}

bool calendar_has_event(const World& w, int type, uint32_t date) {
  if (w.calendar.size() != kCalendarRows) return false;
  for (const CalendarSlot& s : w.calendar[size_t(calendar_row(date))])
    if (s.type == type && s.date == date) return true;
  return false;
}

std::vector<uint16_t> calendar_day_events(const World& w, uint32_t date) {
  std::vector<uint16_t> out;
  if (w.calendar.size() != kCalendarRows) return out;
  for (const CalendarSlot& s : w.calendar[size_t(calendar_row(date))])
    if (!is_free(s) && s.date == date) out.push_back(s.type);
  return out;
}

std::optional<uint32_t> calendar_event_date(const World& w, int type) {
  std::optional<uint32_t> found;
  for (const CalendarRow& row : w.calendar)
    for (const CalendarSlot& s : row)
      if (s.type == type) { found = s.date; break; }  // first slot of the row; a later row overwrites
  return found;
}

std::map<int, uint32_t> calendar_event_dates(const World& w) {
  std::map<int, uint32_t> out;
  for (const CalendarRow& row : w.calendar) {
    std::map<int, uint32_t> first;  // first slot of this row per type
    for (const CalendarSlot& s : row)
      if (!is_free(s)) first.emplace(int(s.type), s.date);
    for (const auto& [k, v] : first) out[k] = v;  // a later row overwrites
  }
  return out;
}

void calendar_prune_row(CalendarRow& row, uint32_t today) {
  if (is_invalid_date(today)) return;
  for (CalendarSlot& s : row) {
    if (s.date == today || is_invalid_date(s.date)) continue;
    // Date steps on the no-leap table between the earlier and the later date: day_number is that table (date.cpp).
    if (std::abs(day_number(s.date) - day_number(today)) > 365) s = CalendarSlot{};
  }
}

void fill_calendar(World& w, const MlTables& t, uint32_t today, int start_row, int user_class, bool own_fake_slots) {
  if (w.calendar.size() != kCalendarRows) w.calendar.assign(kCalendarRows, CalendarRow{});
  const int start = std::clamp(start_row, 0, int(kCalendarRows) - 1);
  uint32_t date = today;
  auto fill_row = [&](CalendarRow& row) {
    const std::vector<MlTables::CalendarEvent> list = events_for_date(t, date, user_class, own_fake_slots);
    calendar_prune_row(row, today);
    for (CalendarSlot& s : row)
      if (s.param == kSeasonFixParam && !in_current_season(s.date, today, w.season_month)) s.param = 0xFFFF;
    for (size_t k = 0; k < list.size() && k < 9; ++k) {
      const int type = list[k].type;
      if (type == kCalendarFreeSlot) continue;
      if (std::any_of(row.begin(), row.end(), [&](const CalendarSlot& s) { return s.type == type && s.date == date; })) continue;
      const auto free = std::find_if(row.begin(), row.end(), is_free);
      if (free == row.end()) continue;
      *free = CalendarSlot{uint16_t(type), uint16_t(list[k].value & 0xFFFF), date};
    }
    date = next_day(date);
  };
  for (int r = start; r < int(kCalendarRows); ++r) fill_row(w.calendar[size_t(r)]);
  for (int r = 0; r < start; ++r) fill_row(w.calendar[size_t(r)]);
}

void calendar_refill(World& w, const MlTables& t, uint32_t today) {
  if (w.calendar.size() != kCalendarRows) return;
  const Team* u = w.team_of(w.manager_club);
  if (!u) u = w.user_team();
  const int cls = u ? user_calendar_class(w, t, u->handle) : 1;
  fill_calendar(w, t, today, calendar_row(today), cls, w.own_fake_slots);
}

void calendar_remove_type(World& w, int type) {
  for (CalendarRow& row : w.calendar)
    for (CalendarSlot& s : row)
      if (s.type == type) s = CalendarSlot{};
}

void calendar_add(World& w, int type, uint32_t date, uint16_t param) {
  if (w.calendar.size() != kCalendarRows) w.calendar.assign(kCalendarRows, CalendarRow{});
  CalendarRow& row = w.calendar[size_t(calendar_row(date))];
  if (std::any_of(row.begin(), row.end(), [&](const CalendarSlot& s) { return s.type == type && s.date == date; })) return;
  const auto free = std::find_if(row.begin(), row.end(), is_free);
  if (free != row.end()) *free = CalendarSlot{uint16_t(type), param, date};
}

}  // namespace pes::ml
