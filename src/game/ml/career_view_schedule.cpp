// The season as the schedule shows it, and the strength of a team. fidelity: read from the Windows binary, compared with two captured pages (22 days):
// the match of a day 0x140CAE960 with 0x140CB0660 and 0x140CAFF70, the event of a day 0x1415165A0 with 0x14151EEE0, its text 0x14150E360 and 0x140CAE610,
// the strength 0x140B060B0 with 0x141513CC0 and 0x1415089E0.
// Left out (UI-P13): the days on which a cup round of the manager's club can still come, the events of the World Selection (54, 55) and of a super cup whose
// clubs are not known yet (40), and the confederations' exceptions for the call-ups of a manager with a national team (21).
#include <algorithm>
#include <functional>

#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/season_build.h"
#include "scout/day_calendar.h"

namespace pes::ml::view {
namespace {

// How many of a line count towards its strength (0x14297FB78).
constexpr int kDefence = 5, kMidfield = 6, kForwards = 3;
constexpr uint32_t kTransferWindow = 1638977, kNegotiationDay = 1901187, kAnnouncement = 1901042;

uint32_t event_text(int event) {
  switch (event) {
    case 1: return 1901040;
    case 2: return kTransferWindow;
    case 9: return kNegotiationDay;
    case 3: case 6: return 1901084;
    case 5: case 8: return 1901085;
    case 12: return 7864666;
    case 13: return 7864665;
    case 14: case 16: return 39976961;
    case 21: return 1901086;
    case 22: return 1901087;
    case 23: return 1901083;
    case 25: return 1901041;
    case 26: return 1901205;
    case 32: return 18284771;
    case 47: return 1704483;
    default: return 0;
  }
}
// What is announced on the day.
uint32_t announced(int event) {
  switch (event) {
    case 27: return 42008664;
    case 28: return 60948528;
    case 29: return 60948576;
    case 30: return 60948577;
    default: return 0;
  }
}

struct Season {
  uint32_t first, next;   // the first day, and the first of the season after it
  explicit Season(const World& w) {
    const int month = w.season_month ? w.season_month : 7, year = date_year(w.date) - (date_month(w.date) < month);
    first = make_date(year, month, 1);
    next = make_date(year + 1, month, 1);
  }
  bool has(uint32_t date) const { return !is_invalid_date(date) && !date_before(date, first) && date_before(date, next); }
};

bool shown(const World& w, const Season& season, const CalendarSlot& e) {
  if (e.type == 0 || e.type == kCalendarFreeSlot || e.param == 0xFFFF || !season.has(e.date)) return false;
  if (e.param < 0xFFEB) return true;
  if (e.param >= 0xFFF5 && e.date != w.date) return false;
  constexpr int kFirstSeason = 2020;
  switch (e.type) {
    case 12: return date_year(season.first) != kFirstSeason;
    case 21: return w.national_job != kNoTeam;
    case 22: return date_year(w.date) != kFirstSeason || date_month(w.date) > 7;
    case 27: return date_month(e.date) != date_month(season.first) || date_year(season.first) != kFirstSeason;
    case 33: case 34: case 35: case 36: case 37: case 38: case 39: case 40: case 51: case 53: case 54: case 55: return false;
    default: return true;
  }
}

// The rounds of the two continental cups that show only once their draw is over: the round of 16, the quarter-finals, the semi-finals.
bool drawn(const World& w, const Match& m) {
  if (m.reg != 4 && m.reg != 6) return true;
  const auto over = [&](int event) { const auto d = calendar_event_date(w, event); return d && !date_before(w.date, *d); };
  const int cup = m.reg == 6;
  switch (m.round) {
    case 46: return over(34 + cup);
    case 51: return over(36 + cup);
    case 52: return over(38 + cup);
    default: return true;
  }
}

}  // namespace

TextLine event_line(int event) {
  if (const uint32_t what = announced(event)) return {kAnnouncement, {{TextValue::Kind::Text, what}}};
  return {event_text(event), {}};
}

std::vector<ScheduleDayView> season_schedule(const World& w) {
  const Season season(w);
  std::vector<std::string> issues;
  const pes::scout::DayCalendar window(w, false, issues);
  std::vector<ScheduleDayView> out;
  uint32_t date = season.first;
  for (; out.size() < kCalendarRows; date = date_from_day_number(day_number(date) + 1)) {
    if (date_month(date) == 2 && date_day(date) == 29) continue;   // the career's calendar has none
    ScheduleDayView v;
    v.day = day_of(date);
    const CalendarSlot* best = nullptr;
    if (!w.calendar.empty())
      for (const CalendarSlot& e : w.calendar[size_t(calendar_row(date))])
        if (e.date == date && shown(w, season, e) && (!best || e.param < best->param)) best = &e;
    if (best) {
      v.event = best->type;
      v.text = v.event == 2 && !window.window_open(date) ? TextLine{kNegotiationDay, {}} : event_line(v.event);
    }
    out.push_back(std::move(v));
  }
  const int first = calendar_row(season.first);
  for (const Match& m : w.matches) {
    const bool his = m.home == w.manager_club || m.away == w.manager_club || (w.national_job != kNoTeam && (m.home == w.national_job || m.away == w.national_job));
    if (!his || m.home == kNoTeam || m.away == kNoTeam || !season.has(m.date) || !drawn(w, m)) continue;
    ScheduleDayView& v = out[size_t((calendar_row(m.date) - first + int(kCalendarRows)) % int(kCalendarRows))];
    v.match = match_view(m);
    v.round = round_text(w, m);
  }
  return out;
}

StrengthView strength_view(const World& w, const DevelopmentTables& t, uint32_t team) {
  const auto found = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.handle == team; });
  if (found == w.teams.end()) return {};
  std::array<std::vector<int>, 4> ratings;   // keepers, defence, midfield, forwards
  for (const uint32_t p : found->roster) {
    const PlayerView v = player_view(w, t, p);
    const size_t line = v.position == Position::GK ? 0 : v.position <= Position::RB ? 1 : v.position <= Position::AMF ? 2 : 3;
    ratings[line].push_back(v.rating);
  }
  for (auto& r : ratings) std::sort(r.begin(), r.end(), std::greater<>());
  // The best `n` of a line; for every one that is missing the last value falls by a fifth, from 40 when there is none at all.
  const auto sum = [](const std::vector<int>& r, int n) {
    float all = 0, last = 0;
    for (int i = 0; i < n; ++i) {
      last = size_t(i) < r.size() && r[size_t(i)] ? float(r[size_t(i)]) : last == 0 ? 40.0f : last * 0.8f;
      all += last;
    }
    return all;
  };
  const auto best = [](const std::vector<int>& r) { return r.empty() ? 0.0f : float(r[0]); };
  const auto scale = [](float v) { return std::min(100, int((std::clamp(v, 50.0f, 100.0f) - 20.0f) * 1.2857143f + 0.5f)); };
  const auto line = [&](size_t which, int n) { return scale((best(ratings[which]) + sum(ratings[which], n) / float(n)) * 0.5f); };
  StrengthView v;
  v.forwards = line(3, kForwards);
  v.midfield = line(2, kMidfield);
  v.defence = scale((best(ratings[0]) + sum(ratings[0], 2) * 0.5f + sum(ratings[1], kDefence) / float(kDefence) + best(ratings[1])) * 0.25f);
  const int rating = team_rating_value(w, t, *found);
  int passed = 0;
  for (const int least : {65, 69, 72, 74, 76, 79, 81, 86}) passed += rating >= least;
  v.stars = std::min(5.0f, float(passed) * 0.5f + 1);
  return v;
}

int club_rank(const World& w, uint32_t team) {
  const auto at = std::find(w.club_ranking.begin(), w.club_ranking.end(), team);
  return at == w.club_ranking.end() ? 0 : int(at - w.club_ranking.begin()) + 1;
}

}  // namespace pes::ml::view
