#include "ml/award_view.h"

#include <string>
#include <vector>

#include "ml/coaches.h"
#include "ml/regulation_queries.h"
#include "scout/day_calendar.h"

namespace pes::ml::view {
namespace {

// given, named: the calendar's events on which it is given and on which the next one's nominees are named.
bool shown_today(const World& w, int given, int named) {
  std::vector<std::string> issues;
  const scout::DayCalendar calendar(w, false, issues);
  return calendar.started(given, w.date) || !calendar.started(named, w.date);
}

}  // namespace

bool players_of_year_shown(const World& w, World::PlayerOfYear::Kind kind) {
  using Kind = World::PlayerOfYear::Kind;
  if (!w.players_of_year[size_t(kind)].published[0].valid()) return false;
  switch (kind) {
    case Kind::World: return shown_today(w, 27, 42);
    case Kind::Uefa: return shown_today(w, 28, 43);
    case Kind::Conmebol: return shown_today(w, 29, 44);
    case Kind::Afc: return shown_today(w, 30, 46);
  }
  return false;
}

bool manager_of_year_shown(const World& w) { return w.coach_of_year.published.coach < w.coaches.size() && shown_today(w, 27, 42); }
bool team_of_month_shown(const World& w) { return w.monthly_eleven.reg >= 0; }

bool is_plain_league(const World& w, int regulation) {
  const auto r = w.reg_words.find(regulation);
  return r != w.reg_words.end() && r->second.type == 1;
}

}  // namespace pes::ml::view
