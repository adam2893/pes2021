// Calendar correction (docs/calendar-refill-proposal-2026-12-13.md, CR-1 and CR-6): the dated day table, its queries, the fill, the
// prune and the save. Internal tests of the port's static reading (session 123: Windows decompiles, PS4 twins agree); no game data.
#include <cstdio>
#include <vector>

#include "ml/calendar.h"
#include "ml/calendar_fill.h"
#include "ml/date.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static CompetitionTables::CalendarEvent ev(int m, int d, int type, uint32_t value = 0, int cls = 4) {
  CompetitionTables::CalendarEvent e;
  e.month = m; e.day = d; e.type = type; e.value = value; e.cls = cls;
  return e;
}

int main() {
  // Rows: the 365-day index (no 29 February), the same as Date_ToDayIndex.
  CHECK(calendar_row(make_date(2024, 2, 28)) == 58 && calendar_row(make_date(2024, 3, 1)) == 59 && calendar_row(make_date(2023, 12, 31)) == 364);
  CHECK(calendar_row(make_date(2023, 13, 1)) == 0);

  // Dated query: a slot of another year in the same row does not answer (Calendar_DayHasEvent compares the date).
  {
    World w;
    calendar_add(w, 6, make_date(2021, 1, 1));
    CHECK(calendar_has_event(w, 6, make_date(2021, 1, 1)));
    CHECK(!calendar_has_event(w, 6, make_date(2022, 1, 1)));
    CHECK(calendar_day_events(w, make_date(2022, 1, 1)).empty());
    calendar_add(w, 6, make_date(2021, 1, 1));  // no duplicate of type and date
    size_t n = 0;
    for (const CalendarSlot& s : w.calendar[0]) n += s.type == 6;
    CHECK(n == 1);
    // Date_FromMonthDay: first slot of a row, the last row holding the type wins.
    calendar_add(w, 6, make_date(2022, 1, 1));  // same row, later slot: the row's first slot answers
    CHECK(calendar_event_date(w, 6) == make_date(2021, 1, 1));
    calendar_add(w, 6, make_date(2021, 1, 2));  // a later row: it wins
    CHECK(calendar_event_date(w, 6) == make_date(2021, 1, 2));
    CHECK(!calendar_event_date(w, 7));
  }

  // Prune: more than 365 days on the no-leap table, in either direction; a slot dated today or invalid stays.
  {
    CalendarRow row{};
    const uint32_t today = make_date(2022, 7, 1);
    row[0] = {5, 0xFFFF, make_date(2021, 7, 1)};   // 365 days before: kept
    row[1] = {5, 0xFFFF, make_date(2021, 6, 30)};  // 366 days before: freed
    row[2] = {5, 0xFFFF, make_date(2023, 7, 1)};   // 365 days after: kept
    row[3] = {5, 0xFFFF, make_date(2023, 7, 2)};   // 366 days after: freed
    row[4] = {5, 0xFFFF, today};
    calendar_prune_row(row, today);
    CHECK(row[0].type == 5 && row[1] == CalendarSlot{} && row[2].type == 5 && row[3] == CalendarSlot{} && row[4].type == 5);
  }

  // Fill: the walk from the start row dated today, one day per row on the no-leap table (28 February -> 1 March, no 29 February), the
  // first 9 events of each date into free slots, param = the event's value low word, no duplicates on a second fill, the odd-year rule.
  {
    MlTables t;
    t.competitions.calendar_events = {ev(1, 1, 6, 0x10006), ev(2, 28, 40), ev(3, 1, 41), ev(7, 1, 1), ev(5, 10, 0x15), ev(6, 10, 0x16), ev(5, 10, 42)};
    World w;
    w.season_month = 7;
    w.year = 2023;
    w.date = make_date(2023, 7, 1);
    w.day = calendar_row(w.date);
    fill_calendar(w, t.competitions, w.date, w.day, 1, true);
    CHECK(calendar_has_event(w, 1, make_date(2023, 7, 1)));
    CHECK(calendar_has_event(w, 6, make_date(2024, 1, 1)) && !calendar_has_event(w, 6, make_date(2023, 1, 1)));
    CHECK(calendar_has_event(w, 40, make_date(2024, 2, 28)) && calendar_has_event(w, 41, make_date(2024, 3, 1)));
    for (const CalendarRow& r : w.calendar) for (const CalendarSlot& s : r) CHECK(!(date_month(s.date) == 2 && date_day(s.date) == 29));
    for (const CalendarSlot& s : w.calendar[0]) if (s.type == 6) CHECK(s.param == 6);
    // 2024 & 3 == 0: types 0x15 / 0x16 in May / June stay; 2025 & 3 == 1 drops them (a fill from 1 July 2024).
    CHECK(calendar_has_event(w, 0x15, make_date(2024, 5, 10)) && calendar_has_event(w, 0x16, make_date(2024, 6, 10)));
    const std::vector<CalendarRow> once = w.calendar;
    fill_calendar(w, t.competitions, w.date, w.day, 1, true);
    CHECK(w.calendar == once);  // idempotent for the same date
    World y = w;
    y.date = make_date(2024, 7, 1);
    y.day = calendar_row(y.date);
    fill_calendar(y, t.competitions, y.date, y.day, 1, true);
    CHECK(!calendar_has_event(y, 0x15, make_date(2025, 5, 10)) && calendar_has_event(y, 42, make_date(2025, 5, 10)));
    CHECK(calendar_has_event(y, 0x15, make_date(2024, 5, 10)));  // the old slot stays until it is over 365 days old
    // The 0xFFE1 fix: a slot outside today's season loses the marker; one inside keeps it.
    World f;
    f.season_month = 7;
    f.calendar.assign(kCalendarRows, CalendarRow{});
    f.calendar[size_t(calendar_row(make_date(2023, 9, 1)))][0] = {77, 0xFFE1, make_date(2023, 9, 1)};
    f.calendar[size_t(calendar_row(make_date(2023, 3, 1)))][0] = {78, 0xFFE1, make_date(2023, 3, 1)};
    fill_calendar(f, CompetitionTables{}, make_date(2023, 8, 1), calendar_row(make_date(2023, 8, 1)), 1, true);
    CHECK(f.calendar[size_t(calendar_row(make_date(2023, 9, 1)))][0].param == 0xFFE1);
    CHECK(f.calendar[size_t(calendar_row(make_date(2023, 3, 1)))][0].param == 0xFFFF);
    // A full row: nothing is added.
    World g;
    g.calendar.assign(kCalendarRows, CalendarRow{});
    for (CalendarSlot& s : g.calendar[size_t(calendar_row(make_date(2023, 7, 1)))]) s = {90, 0, make_date(2023, 7, 1)};
    MlTables t1;
    t1.competitions.calendar_events = {ev(7, 1, 1)};
    fill_calendar(g, t1.competitions, make_date(2023, 7, 1), calendar_row(make_date(2023, 7, 1)), 1, true);
    CHECK(!calendar_has_event(g, 1, make_date(2023, 7, 1)));

    // The event of a day that a page shows, and what a stop leaves behind.
    {
      World h;
      h.date = make_date(2020, 8, 1);
      for (int day : {1, 2, 3}) calendar_add(h, 9, make_date(2020, 8, day), 0xFFF5);
      calendar_add(h, 59, make_date(2020, 8, 1), 0xFFFF);
      CHECK(calendar_shown_slot(h, h.date)->type == 9);
      CHECK(!calendar_shown_slot(h, make_date(2020, 8, 2)));      // only on its own day
      calendar_keep_shown(h);
      h.date = make_date(2020, 8, 3);
      CHECK(calendar_shown_slot(h, make_date(2020, 8, 1)) && calendar_shown_slot(h, make_date(2020, 8, 1))->param == kRankKept);
      CHECK(!calendar_shown_slot(h, make_date(2020, 8, 2)));      // no stop there
      calendar_add(h, 1, h.date, 1);
      calendar_keep_shown(h);
      CHECK(calendar_shown_slot(h, h.date)->param == 1);          // shown on every day anyway: untouched
      h.date = make_date(2021, 7, 1);
      CHECK(!calendar_shown_slot(h, make_date(2020, 8, 1)));      // another season
      // What only some clubs see: the draw of the Asian quarter-finals, and the match the winner of the club world cup gets.
      h.manager_club = 7;
      const uint32_t draw = make_date(2022, 5, 28), chosen = make_date(2022, 4, 25);
      calendar_add(h, 40, draw, 0xFFEB);
      calendar_add(h, 54, chosen, 0xFFEB);
      Match m;
      m.reg = 16, m.round = 51, m.home = 8, m.away = 9;
      h.matches = {m};
      CHECK(!calendar_shown_slot(h, draw) && !calendar_shown_slot(h, chosen));
      h.matches[0].away = 7;
      CHECK(calendar_shown_slot(h, draw)->type == 40);
      h.reg_words[1].type = 3;
      m.reg = 1, m.round = 0x35, m.home = 7, m.played = true, m.home_goals = m.goals.home = 1, m.away_goals = m.goals.away = 0;
      h.matches.push_back(m);
      CHECK(!calendar_shown_slot(h, chosen));                     // the day has not come
      h.date = chosen;
      CHECK(calendar_shown_slot(h, chosen)->type == 54);
      h.manager_club = 9;
      CHECK(!calendar_shown_slot(h, chosen));
    }

    // CR-6: the dated table round-trips through both save kinds and is hashed.
    const pes::competition::Xorshift128 rng{{1, 2, 3, 4}};
    for (const bool session : {false, true}) {
      const auto bytes = session ? save_session(w, rng, nullptr) : save_career(w);
      const WorldSave s = load_world(bytes);
      CHECK(s.world.calendar == w.calendar && s.world.own_fake_slots == w.own_fake_slots);
      CHECK(world_state::snapshot(s.world, rng) == world_state::snapshot(w, rng));
    }
    CHECK(world_state::snapshot(w, rng) != world_state::snapshot(y, rng));
  }
  std::printf(fails ? "FAILED\n" : "calendar ok\n");
  return fails ? 1 : 0;
}
