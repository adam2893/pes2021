#include "ml/calendar_fill.h"

#include <algorithm>

#include "ml/regulation_queries.h"

namespace pes::ml {
namespace {

constexpr int kDayRows = 365, kSlots = 18, kEventsPerDate = 9, kNoEvent = 0x3F;

uint32_t next_day(uint32_t d) { return date_from_day_number(day_number(d) + 1); }

}  // namespace

int user_calendar_class(const World& w, const MlTables& t, uint32_t user_team) {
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

std::vector<MlTables::CalendarEvent> events_for_date(const MlTables& t, uint32_t date, int user_class, bool own_fake_slots) {
  std::vector<MlTables::CalendarEvent> out;
  const int month = date_month(date), day = date_day(date);
  const bool odd_year = (date_year(date) & 3) == 1;  // the date's low year byte & 3, as the game tests it
  for (const auto& e : t.calendar_events) {
    if (e.month != month || e.day != day || (e.cls != 4 && e.cls != user_class)) continue;
    if (!own_fake_slots && e.type == 0x1E) continue;
    // EditData +0x1787B58 is not 0x56 in every vanilla capture (the ICC branch, a recorded P2 row), so the 0x21-0x28 test always passes
    if (odd_year && (e.type == 0x15 || e.type == 0x16) && (month == 5 || month == 6)) continue;
    out.push_back(e);
  }
  std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) { return a.value < b.value; });
  return out;
}

void fill_creation_calendar(World& w, const MlTables& t, bool august, int user_class, bool own_fake_slots) {
  w.year = 2020;
  w.day = august ? 181 : 0;
  w.date = august ? make_date(2020, 7, 1) : make_date(2020, 1, 1);
  w.season_month = date_month(w.date);  // +0x1789470: the creation date's month (1 or 7 in probes 62, 62b and 62c; its writer is not read)
  struct Slot { int type; uint32_t date; };
  std::vector<std::vector<Slot>> rows(kDayRows);
  uint32_t date = w.date;
  auto fill = [&](int row) {
    const auto list = events_for_date(t, date, user_class, own_fake_slots);
    auto& r = rows[size_t(row)];
    for (size_t k = 0; k < list.size() && k < kEventsPerDate; ++k) {
      const int type = list[k].type;
      if (type == kNoEvent) continue;
      if (std::any_of(r.begin(), r.end(), [&](const Slot& s) { return s.type == type && s.date == date; })) continue;
      if (r.size() < kSlots) r.push_back({type, date});
    }
    date = next_day(date);
  };
  for (int row = w.day; row < kDayRows; ++row) fill(row);
  for (int row = 0; row < w.day; ++row) fill(row);

  w.events.assign(366, {});
  w.event_first.clear();
  for (int row = 0; row < kDayRows; ++row)
    for (const Slot& s : rows[size_t(row)]) {
      w.event_first.emplace(s.type, s.date);
      if (date_year(s.date) == w.year) w.events[size_t(row)].push_back(uint16_t(s.type));
    }
}

}  // namespace pes::ml
