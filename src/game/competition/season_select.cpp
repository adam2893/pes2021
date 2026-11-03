#include "competition/season_select.h"

#include <algorithm>

namespace pes::competition {
namespace {

bool fires(int32_t ev_day, int32_t ev_year, uint16_t day, uint16_t year, bool any_year) {
  // The game compares only the low 2 bits of the year.
  return ev_day == day && (any_year || ev_year == -1 || ((static_cast<uint32_t>(ev_year) ^ year) & 3) == 0);
}

bool contains(const std::vector<int32_t>& v, int32_t k) { return std::find(v.begin(), v.end(), k) != v.end(); }

}  // namespace

SeasonSelection select_season(std::span<const SeasonEvent> events, std::span<const IncludeEntry> entries,
                              std::span<const uint16_t> existing, uint16_t day, uint16_t year, bool any_year) {
  SeasonSelection out;
  if (year <= 2019) return out;
  for (const SeasonEvent& e : events) {
    if (fires(e.day, e.year, day, year, any_year)) out.events.push_back(e.key);
    if (fires(e.day2, e.year2, day, year, any_year)) out.events2.push_back(e.key);
  }
  if (out.empty()) return out;
  for (const IncludeEntry& i : entries) {
    if (std::find(existing.begin(), existing.end(), i.regulation_id) == existing.end()) continue;
    if (contains(out.events, i.event_key)) out.include.push_back(i.regulation_id);
    if (contains(out.events2, i.event_key)) out.include2.push_back(i.regulation_id);
  }
  return out;
}

void apply_loader_year_bump(std::vector<SeasonEvent>& events, uint16_t date_year) {
  if (date_year != 2020 && date_year != 2021) return;
  for (auto& e : events)
    if (e.key == 13) { ++e.year; ++e.year2; }
}

bool ml_keeps_regulation(uint16_t id, uint8_t ml_class) {
  if (id == 149 || id == 150 || id == 157 || id == 158 || id == 177) return false;
  return ml_class != 0 && (ml_class < 49 || ml_class > 53);
}

}  // namespace pes::competition
