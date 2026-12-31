#include "ml/award_view.h"

#include <algorithm>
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

int season_eleven_due(const World& w, uint32_t club, uint32_t day) {
  const int league = first_league_regulation(w, club);
  const World::RegWords* own = reg_of(w, league);
  if (!own) return -1;
  const auto last_round = [&](int reg, bool or_later) {
    return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& m) {
      return m.reg == reg && (m.date == day || (or_later && day_number(m.date) > day_number(day))) && m.round + 1 == filed_rounds(w, reg);
    });
  };
  bool halves = false, divided = false;
  for (const auto& [id, r] : w.reg_words) {
    if (r.kind != own->kind) continue;
    halves |= r.period() >= 6 && r.period() <= 8;
    divided |= r.period() >= 11 && r.period() <= 15;
  }
  const auto due = [&] {
    if (halves)   // 7, 9 and 16 the opening ones, 8, 10 and 17 the closing ones (0x1414CF460, 0x1414CF6C0)
      return std::any_of(w.reg_words.begin(), w.reg_words.end(), [&](const auto& row) {
        const int period = row.second.period();
        return row.second.area() == own->area() && ((period >= 7 && period <= 10) || period == 16 || period == 17) && regulation_complete(w, row.first) && last_round(row.first, false);
      });
    const auto parts = competition_regulations(w, own->kind);
    if (divided)
      return own->period() == 11 && regulation_complete(w, league) &&
             std::any_of(parts.begin(), parts.end(), [&](int id) { const int p = reg_of(w, id)->period(); return p != 12 && p != 23 && last_round(id, true); });
    return std::all_of(parts.begin(), parts.end(), [&](int id) { return regulation_complete(w, id); }) && last_round(league, false);
  };
  if (!due()) return -1;
  int shown = competition_stage(w, own->kind, 1);   // the page's own choice (0x140B1B280)
  if (const int before = country_regulation(w, shown, 11); before != 0xFFFF) shown = before;
  if (shown < 0) shown = competition_stage(w, own->kind, 3);
  return w.awards.count(shown) ? shown : -1;
}

}  // namespace pes::ml::view
