// The season as the schedule shows it, and the strength of a team. fidelity: read from the Windows binary, compared with two captured pages (22 days):
// the match of a day 0x140CAE960 with 0x140CB0660 and 0x140CAFF70, the event of a day 0x1415165A0 with 0x14151EEE0, its text 0x14150E360 and 0x140CAE610,
// the strength 0x140B060B0 with 0x141513CC0 and 0x1415089E0.
// the days on which a round can still come 0x140CAEE60 and 0x140CADE70.
#include <algorithm>
#include <bit>
#include <functional>

#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/ml_day_internal.h"
#include "ml/regulation_queries.h"
#include "ml/season_build.h"
#include "ml/season_detail.h"
#include "scout/day_calendar.h"

namespace pes::ml::view {
namespace {

// How many of a line count towards its strength (0x14297FB78).
constexpr int kDefence = 5, kMidfield = 6, kForwards = 3;
constexpr uint32_t kTransferWindow = 1638977, kNegotiationDay = 1901187, kAnnouncement = 1901042;
constexpr uint32_t kAsianCup = 60948573, kQuarterFinals = 60948507, kDraw = 60948557, kTwoTexts = 0x4E0116;   // an event's words put together of three texts
constexpr int kAsianDraw = 40;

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
    case 54: return 5112084;
    case 55: return 18088929;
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

struct ExpectedRound { int day, reg, round, leg; };

// The rounds a team can still play (0x140CAEE60), in the order in which a day takes the first: of each competition it is in, those whose matches are not
// drawn yet, and those of the stages that follow as long as it is not out.
class ExpectedRounds {
 public:
  ExpectedRounds(const World& w, const CompetitionTables& t) : w_(w), t_(t) {}

  void of(uint32_t team) {
    const auto found = std::find_if(w_.teams.begin(), w_.teams.end(), [&](const Team& x) { return x.handle == team; });
    if (found == w_.teams.end()) return;
    for (const auto& [reg, r] : w_.reg_words) {
      if (over(r) || !member(*found, reg)) continue;
      bool in = !out(reg, r, team);
      if (r.period() == 6) continue;   // the sum of an opening and a closing half
      const auto dates = season_detail::date_list(w_, t_, reg).value_or(Dates{});
      if (!dates.empty() && !known(reg, r)) add(reg, dates, 0, false);
      if (!dates.empty() && in && r.type == 3) {
        // As in the original, the competitions after one whose next stage already has him are not looked at.
        if (const auto* next = reg_of(w_, r.next); next && known(r.next, *next) && member(*found, r.next)) return;
        add(reg, dates, round_of(reg, team), true);
      }
      for (int stage = in ? r.next : -1; stage != -1;) {
        const World::RegWords* s = reg_of(w_, stage);
        if (!s) break;
        if (!over(*s)) {
          if (known(stage, *s) && !member(*found, stage)) break;
          in = !out(stage, *s, team);
          if (const auto* next = reg_of(w_, s->next); next && known(s->next, *next) && !member(*found, s->next)) break;
          if (in) add(stage, season_detail::date_list(w_, t_, stage).value_or(Dates{}), 0, false);
          else break;
        }
        stage = s->next;
      }
    }
  }
  const std::vector<ExpectedRound>& all() const { return all_; }

 private:
  using Dates = std::vector<pes::competition::RoundDate>;

  // The original asks the bit 0x100 of the regulation, which a career of ours does not set when a stage is drawn during the season (UI-P15).
  bool known(int reg, const World::RegWords& r) const {
    return r.may_enter() || std::any_of(w_.matches.begin(), w_.matches.end(), [&](const Match& m) { return m.reg == reg && m.home != kNoTeam; });
  }
  bool over(const World::RegWords& r) const {
    const std::vector<int> stages = competition_regulations(w_, r.kind);
    return std::all_of(stages.begin(), stages.end(), [&](int s) { return regulation_complete(w_, s); });
  }
  bool member(const Team& team, int reg) const {
    if (std::any_of(team.competitions.begin(), team.competitions.end(), [&](const auto& c) { return c.reg == reg; })) return true;
    const auto list = w_.reg_teams.find(reg);
    return list != w_.reg_teams.end() && std::find(list->second.begin(), list->second.end(), team.handle) != list->second.end();
  }
  bool out(int reg, const World::RegWords& r, uint32_t team) const {
    constexpr int kLost = 1;
    return r.type == 3 && std::any_of(w_.matches.begin(), w_.matches.end(), [&](const Match& m) {
      return m.reg == reg && (m.home == team || m.away == team) && team_match_outcome(w_, int(m.record), team) == kLost;
    });
  }
  // The first round that has the team, else the last one that is filed.
  int round_of(int reg, uint32_t team) const {
    int first = -1, last = 0;
    for (const Match& m : w_.matches) {
      if (m.reg != reg) continue;
      last = std::max(last, int(m.round));
      if ((m.home == team || m.away == team) && (first < 0 || int(m.round) < first)) first = int(m.round);
    }
    return first < 0 ? last : first;
  }
  // Whether a competition of its size has the round (0x1415476E0).
  bool has_round(int reg, int round) const {
    constexpr int kThirdPlace = 54;
    const World::RegWords& r = w_.reg_words.at(reg);
    const auto list = w_.reg_teams.find(reg);
    const uint32_t teams = known(reg, r) ? list != w_.reg_teams.end() ? uint32_t(list->second.size()) : r.live_teams() : r.places();
    if (round == kThirdPlace) return teams >= 4 && r.third_place_match();
    const uint32_t bracket = std::bit_ceil(teams);
    for (uint32_t size = bracket; size > 1; size /= 2) if (int(pes::competition::knockout_round_code(bracket, size)) == round) return true;
    return false;
  }
  void add(int reg, const Dates& dates, int from, bool check) {
    for (const auto& d : dates) if (!check || (d.round >= from && has_round(reg, d.round))) all_.push_back({d.day, reg, d.round, d.flags});
  }

  const World& w_;
  const CompetitionTables& t_;
  std::vector<ExpectedRound> all_;
};

}  // namespace

TextLine event_line(int event) {
  if (const uint32_t what = announced(event)) return {kAnnouncement, {{TextValue::Kind::Text, what}}};
  if (event == kAsianDraw) return {kTwoTexts, {{TextValue::Kind::Text, kAsianCup}, {TextValue::Kind::Names, uint64_t(kQuarterFinals) << 32 | kDraw}}};
  return {event_text(event), {}};
}

bool rivals(const World& w, const CompetitionTables& t, uint32_t a, uint32_t b) {
  return pes::competition::get_relation(t.derbies, a, b).has_value() || detail::is_rival(w, a, b);
}

std::vector<ScheduleDayView> season_schedule(const World& w, const CompetitionTables& t) {
  const SeasonDays season(w);
  std::vector<std::string> issues;
  const pes::scout::DayCalendar window(w, false, issues);
  std::vector<ScheduleDayView> out;
  uint32_t date = season.first;
  for (; out.size() < kCalendarRows; date = date_from_day_number(day_number(date) + 1)) {
    if (date_month(date) == 2 && date_day(date) == 29) continue;   // the career's calendar has none
    ScheduleDayView v;
    v.day = day_of(date);
    v.window = window.window_open(date);
    if (const CalendarSlot* best = calendar_shown_slot(w, date)) {
      v.event = best->type;
      v.until_reached = best->param >= kRankToday && best->param < kRankHidden;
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
    if (const auto* r = reg_of(w, m.reg); r && r->type == 4) v.ball = r->w230 == 1 ? ScheduleDayView::Ball::nations : ScheduleDayView::Ball::clubs;
    v.until_reached = false;
    v.round = round_text(w, m);
  }
  ExpectedRounds rounds(w, t);
  rounds.of(w.manager_club);
  if (w.national_job != kNoTeam) rounds.of(w.national_job);
  const int today = (calendar_row(w.date) - first + int(kCalendarRows)) % int(kCalendarRows);
  for (const ExpectedRound& e : rounds.all()) {
    if (e.day < 0 || e.day >= int(kCalendarRows)) continue;
    const int row = (e.day - first + int(kCalendarRows)) % int(kCalendarRows);
    ScheduleDayView& v = out[size_t(row)];
    if (row <= today || v.match || v.event || v.expected) continue;
    v.expected = e.reg;
    v.round = expected_round_text(w, e.reg, e.round, e.leg);
  }
  return out;
}

std::vector<NationalFixture> national_schedule(const World& w, const CompetitionTables& t) {
  const uint32_t nation = w.national_job;
  std::vector<std::pair<uint32_t, NationalFixture>> found;
  if (nation == kNoTeam) return {};
  const auto add = [&](uint32_t date, const Match& m, uint32_t opponent) { found.push_back({date, {day_of(date), m.reg, round_text(w, m), opponent}}); };
  const auto his = [&](const Match& m) { return m.home == nation || m.away == nation; };
  const auto in_round = [&](const Match& m) {
    return std::any_of(w.matches.begin(), w.matches.end(), [&](const Match& o) { return o.reg == m.reg && o.round == m.round && his(o); });
  };
  constexpr int kFriendlies = 56, kThirdPlace = 54;
  const int group = nation_group(w, nation);
  int last = -1;
  for (const auto& day : matches_by_day(w))
    for (const Match* one : day) {
      const Match& m = *one;
      const World::RegWords* r = reg_of(w, m.reg);
      if (date_before(m.date, w.date) || !r || r->w230 != 1 || !in_round(m)) continue;
      if (his(m)) {
        add(m.date, m, m.home == nation ? m.away : m.home);
        if (m.reg != kFriendlies) last = m.reg;
        break;
      }
      if (const int of = confederation_group(w, m.reg); m.home == kNoTeam && (of == group || of == 6)) { add(m.date, m, kNoTeam); break; }
    }
  if (const World::RegWords* r = last < 0 ? nullptr : reg_of(w, last)) {
    Match open;
    open.reg = r->type == 3 ? r->w76 : r->next;
    for (const auto& d : season_detail::date_list(w, t, open.reg).value_or(std::vector<pes::competition::RoundDate>{})) {
      if (d.round == kThirdPlace) continue;
      // The year: of the season's start, one later for its second half (0x141575EA0), and one later again for a day that is over.
      uint32_t date = season_detail::season_date(w, d.day);
      if (!date_before(w.date, date)) date = make_date(date_year(date) + 1, date_month(date), date_day(date));
      open.round = d.round;
      open.rules.leg = d.flags & 3;
      add(date, open, kNoTeam);
    }
  }
  std::stable_sort(found.begin(), found.end(), [](const auto& a, const auto& b) { return date_before(a.first, b.first); });
  std::vector<NationalFixture> out;
  for (auto& [_, f] : found) out.push_back(std::move(f));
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
