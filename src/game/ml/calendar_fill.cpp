#include "ml/calendar_fill.h"

#include <algorithm>

#include "ml/calendar.h"
#include "ml/competition_mode.h"
#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

}  // namespace

int user_calendar_class(const World& w, const CompetitionTables& t, uint32_t user_team) {
  int area = 0x1D;
  for (const auto& [id, n] : w.regs) {
    const auto* r = reg_of(w, id);
    if (!r || !is_league_type(period_of(*r))) continue;
    const auto lt = w.reg_teams.find(id);
    if (lt != w.reg_teams.end() && std::find(lt->second.begin(), lt->second.end(), user_team) != lt->second.end()) { area = area_of(*r); break; }
  }
  if (area == 0) return 1;
  const auto z = t.area_zone.find(area);
  const int zone = z == t.area_zone.end() ? 5 : z->second;
  return zone == 5 ? (first_league_regulation(w, user_team) != 99 ? 1 : 0) : zone;
}

std::vector<CompetitionTables::CalendarEvent> events_for_date(const CompetitionTables& t, uint32_t date, int user_class, bool own_fake_slots, const World::Mode& mode) {
  std::vector<CompetitionTables::CalendarEvent> out;
  const int month = date_month(date), day = date_day(date);
  const bool league = mode.kind == World::Mode::Kind::league, alone = league && (own_rules(mode) || mode.people.size() > 1);
  const bool odd_year = (date_year(date) & 3) == 1;  // the date's low year byte & 3, as the game tests it
  for (const auto& e : t.calendar_events) {
    if (e.month != month || e.day != day || (e.cls != 4 && e.cls != user_class)) continue;
    if (!own_fake_slots && e.type == 0x1E) continue;
    if (league && e.flag8 != 0) continue;
    if (alone && e.type >= 0x21 && e.type <= 0x28) continue;
    if (odd_year && (e.type == 0x15 || e.type == 0x16) && (month == 5 || month == 6)) continue;
    out.push_back(e);
  }
  std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.value < b.value; });
  return out;
}

void fill_creation_calendar(World& w, const CompetitionTables& t, bool august, int user_class, bool own_fake_slots) {
  set_date(w, make_date(2020, august ? 7 : 1, 1));
  w.season_month = date_month(w.date);  // +0x1789470: the creation date's month (1 or 7 in probes 62, 62b and 62c; its writer is not read)
  // The day table holds no event at creation: the fill's prune and its 0xFFE1 fix have nothing to act on (ml/calendar.h).
  w.calendar.assign(kCalendarRows, CalendarRow{});
  w.own_fake_slots = own_fake_slots;
  fill_calendar(w, t, w.date, w.day, user_class, own_fake_slots);
}

}  // namespace pes::ml
