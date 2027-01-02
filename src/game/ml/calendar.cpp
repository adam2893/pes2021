#include "ml/calendar.h"

#include <algorithm>
#include <cstdlib>

#include "ml/calendar_fill.h"
#include "ml/date.h"
#include "ml/national_squads.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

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

// Puts a date's events into its row where they are missing.
static void add_events(CalendarRow& row, const CompetitionTables& t, uint32_t date, int user_class, bool own_fake_slots, const World::Mode& mode) {
  const std::vector<CompetitionTables::CalendarEvent> list = events_for_date(t, date, user_class, own_fake_slots, mode);
  for (size_t k = 0; k < list.size() && k < 9; ++k) {
    const int type = list[k].type;
    if (type == kCalendarFreeSlot) continue;
    if (std::any_of(row.begin(), row.end(), [&](const CalendarSlot& s) { return s.type == type && s.date == date; })) continue;
    const auto free = std::find_if(row.begin(), row.end(), is_free);
    if (free == row.end()) continue;
    *free = CalendarSlot{uint16_t(type), uint16_t(list[k].value & 0xFFFF), date};
  }
}

void fill_calendar(World& w, const CompetitionTables& t, uint32_t today, int start_row, int user_class, bool own_fake_slots) {
  if (w.calendar.size() != kCalendarRows) w.calendar.assign(kCalendarRows, CalendarRow{});
  const int start = std::clamp(start_row, 0, int(kCalendarRows) - 1);
  uint32_t date = today;
  auto fill_row = [&](CalendarRow& row) {
    calendar_prune_row(row, today);
    for (CalendarSlot& s : row)
      if (s.param == kRankKept && !in_current_season(s.date, today, w.season_month)) s.param = kRankHidden;
    add_events(row, t, date, user_class, own_fake_slots, w.mode);
    date = next_day(date);
  };
  for (int r = start; r < int(kCalendarRows); ++r) fill_row(w.calendar[size_t(r)]);
  for (int r = 0; r < start; ++r) fill_row(w.calendar[size_t(r)]);
}

void calendar_new_club(World& w, const CompetitionTables& t) {
  const Team* club = w.team_of(w.manager_club);
  if (!club || w.calendar.size() != kCalendarRows) return;
  const int season = calendar_type(w, t, first_league_regulation(w, club->handle)), cls = user_calendar_class(w, t, club->handle);
  const bool august = season == 0 || season == 3;
  uint32_t day = make_date(date_year(w.date), 1, 1);
  for (CalendarRow& row : w.calendar) {
    const uint32_t date = august && date_month(day) <= 6 && date_month(w.date) >= 7 ? make_date(date_year(day) + 1, date_month(day), date_day(day)) : day;
    if (season != 5)
      for (CalendarSlot& s : row)
        if (std::any_of(t.calendar_events.begin(), t.calendar_events.end(), [&](const CompetitionTables::CalendarEvent& e) {
              return e.cls != 4 && e.cls != season && e.type == s.type && e.month == date_month(s.date) && e.day == date_day(s.date);
            }))
          s = CalendarSlot{};
    calendar_prune_row(row, w.date);
    add_events(row, t, date, cls, w.own_fake_slots, w.mode);
    day = next_day(day);
  }
}

void calendar_refill(World& w, const CompetitionTables& t, uint32_t today) {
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

SeasonDays::SeasonDays(const World& w) {
  const int month = w.season_month ? w.season_month : 7, year = date_year(w.date) - (date_month(w.date) < month);
  first = make_date(year, month, 1);
  next = make_date(year + 1, month, 1);
}
bool SeasonDays::has(uint32_t date) const { return !is_invalid_date(date) && !date_before(date, first) && date_before(date, next); }

namespace {

bool shown(const World& w, const SeasonDays& season, const CalendarSlot& e) {
  if (e.type == 0 || e.type == kCalendarFreeSlot || e.param == kRankHidden || !season.has(e.date)) return false;
  if (e.param < kRankFirstConditional) return true;
  if (e.param >= kRankToday && e.date != w.date) return false;
  constexpr int kFirstSeason = 2020, kClubWorldCup = 1, kAsianKnockout = 16, kQuarterFinals = 51;
  switch (e.type) {
    case 12: return date_year(season.first) != kFirstSeason;
    case 21: return w.national_job != pes::competition::kInvalidTeamHandle;
    case 22: return date_year(w.date) != kFirstSeason || date_month(w.date) > 7;
    case 27: return date_month(e.date) != date_month(season.first) || date_year(season.first) != kFirstSeason;
    case 40:   // the Asian cup's draw of the quarter-finals, for a club that is among them
      return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == kAsianKnockout && m.round == kQuarterFinals && (m.home == w.manager_club || m.away == w.manager_club); });
    case 54: case 55:   // the match against the World Selection, which the winner of the club world cup gets: known from the day on
      return !date_before(w.date, e.date) && knockout_winner(w, kClubWorldCup) == w.manager_club;
    case 33: case 34: case 35: case 36: case 37: case 38: case 39: case 51: case 53: return false;
    default: return true;
  }
}

// The position in the date's row; -1: no event is shown.
int shown_position(const World& w, uint32_t date) {
  if (w.calendar.size() != kCalendarRows) return -1;
  const SeasonDays season(w);
  const CalendarRow& row = w.calendar[size_t(calendar_row(date))];
  int best = -1;
  for (int k = 0; k < int(row.size()); ++k)
    if (row[size_t(k)].date == date && shown(w, season, row[size_t(k)]) && !(row[size_t(k)].type == kCallUpDay && !names_squad(w, w.national_job, date)) && (best < 0 || row[size_t(k)].param < row[size_t(best)].param)) best = k;
  return best;
}

}  // namespace

const CalendarSlot* calendar_shown_slot(const World& w, uint32_t date) {
  const int k = shown_position(w, date);
  return k < 0 ? nullptr : &w.calendar[size_t(calendar_row(date))][size_t(k)];
}

void calendar_keep_shown(World& w) {
  const int k = shown_position(w, w.date);
  if (k < 0) return;
  CalendarSlot& e = w.calendar[size_t(calendar_row(w.date))][size_t(k)];
  if (e.param >= kRankFirstConditional) e.param = kRankKept;
}

void calendar_add(World& w, int type, uint32_t date, uint16_t param) {
  if (w.calendar.size() != kCalendarRows) w.calendar.assign(kCalendarRows, CalendarRow{});
  CalendarRow& row = w.calendar[size_t(calendar_row(date))];
  if (std::any_of(row.begin(), row.end(), [&](const CalendarSlot& s) { return s.type == type && s.date == date; })) return;
  const auto free = std::find_if(row.begin(), row.end(), is_free);
  if (free != row.end()) *free = CalendarSlot{uint16_t(type), param, date};
}

}  // namespace pes::ml
