#include "scout/day_calendar.h"

#include <algorithm>

#include "ml/calendar.h"
#include "ml/date.h"

namespace pes::scout {
namespace {

uint32_t add_days(uint32_t d, int n) { return ml::date_from_day_number(ml::day_number(d) + n); }
bool before(uint32_t a, uint32_t b) { return ml::date_before(a, b); }

}  // namespace

DayCalendar::DayCalendar(const ml::World& w, bool creation, std::vector<std::string>& issues) : season_month_(w.season_month) {
  auto issue = [&](const std::string& s) { if (std::find(issues.begin(), issues.end(), s) == issues.end()) issues.push_back(s); };
  (void)creation;
  // The day table's slots as the game holds them (World::calendar, the dated table): the season queries below read them directly.
  if (w.calendar.size() != ml::kCalendarRows) { issue("the World holds no calendar: calendar queries not valid"); return; }
  if (w.season_month < 1 || w.season_month > 12) { issue("the season month is not set: calendar queries not valid"); return; }
  for (const ml::CalendarRow& row : w.calendar)
    for (const ml::CalendarSlot& s : row)
      if (s.type != ml::kCalendarFreeSlot && s.type != 0) slots_.push_back({s.type, s.date});
}

// The ML season holding d: from the first of month M (+0x1789470) in y0 = d's year, less one when d's month is before M, to the day before
// the next one.
std::pair<uint32_t, uint32_t> DayCalendar::season_of(uint32_t d) const {
  const int m = season_month_;
  const int y0 = ml::date_year(d) - (ml::date_month(d) < m ? 1 : 0);
  return {ml::make_date(y0, m, 1), add_days(ml::make_date(y0 + 1, m, 1), -1)};
}

// An event of type `type` in d's season dated before d (strict) / on or before d.
bool DayCalendar::event_by(int type, uint32_t d, bool inclusive) const {
  const auto [lo, hi] = season_of(d);
  for (const Slot& s : slots_) {
    if (s.type != type || before(hi, s.date) || before(s.date, lo)) continue;
    if (before(s.date, d) || (inclusive && s.date == d)) return true;
  }
  return false;
}

namespace {
void add_unique(std::vector<std::string>& issues, const std::string& s) {
  if (std::find(issues.begin(), issues.end(), s) == issues.end()) issues.push_back(s);
}
uint32_t event_date(const ml::World& w, int type, std::vector<std::string>& issues) {  // Date_FromMonthDay: month and day used
  const std::optional<uint32_t> ev = ml::calendar_event_date(w, type);
  if (!ev) {
    add_unique(issues, "calendar event " + std::to_string(type) + " missing: club-pass dates not valid");
    return ml::make_date(2020, 1, 1);
  }
  return *ev;
}
}  // namespace

uint32_t next_event_pair(const ml::World& w, int ev_a, int ev_b, uint32_t d, std::vector<std::string>& issues) {
  const uint32_t ra = event_date(w, ev_a, issues), rb = event_date(w, ev_b, issues);
  const int y = ml::date_year(d);
  auto clamp = [&](uint32_t r) {
    const int m = ml::date_month(r), len = ml::month_length(m);
    int day = ml::date_day(r);
    if (len < day) day = len;
    else if (day == 0) day = 1;
    return ml::make_date(y, m, day);
  };
  const uint32_t a = clamp(ra), b = clamp(rb);
  const bool a_first = !before(b, a);
  const uint32_t first = a_first ? a : b, second = a_first ? b : a;
  const uint32_t third = ml::make_date(y + 1, ml::date_month(a_first ? ra : rb), ml::date_day(a_first ? ra : rb));
  if (before(d, first)) return first;
  if (before(d, second)) return second;
  return third;
}

bool transfer_fee_waived(const ml::World& w, const DayCalendar& cal, uint32_t player, uint32_t today, std::vector<std::string>& issues) {
  const ml::Player& pl = w.players[player];
  const uint32_t state = pl.w13c & 0xF;
  if (state > 1 && state != 6) return true;
  const uint32_t c = ml::contract_date(pl);
  if (ml::is_invalid_date(c) || ml::days_between(c, today) >= 0x16E) return false;
  int n = cal.window_open(today) ? 1 : 0;
  for (uint32_t d = next_event_pair(w, 3, 6, today, issues); before(d, c); d = next_event_pair(w, 3, 6, d, issues)) ++n;
  return n < 2;
}

}  // namespace pes::scout
