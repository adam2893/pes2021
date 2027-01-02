#include "career_screens.h"

#include <algorithm>

#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/diary.h"
#include "ml/mailbox.h"
#include "ml/regulation_queries.h"

namespace pes::platform {
namespace {

namespace view = pes::ml::view;
using view::kNoTeam;

// Numbers in the game's text files.
constexpr uint32_t kJanuary = 1638812, kMonthOfYear = 1901092, kRank = 1638552;
constexpr uint32_t kTransferWindow = 1638977;
constexpr uint32_t kDate = 7078092, kMonthDay = 7078093, kMonthList = 17694856, kTime = 7078117, kHashtag = 3342528;

uint32_t number_of(uint32_t team) { return team == kNoTeam ? 0 : view::team_id(team); }

}  // namespace

CareerScreens::CareerScreens(const CareerSession& session) : s_(session) {
  // Records of 16 bytes: the team, a 4, its two colours, the same two again (FINDINGS 2026-12-29, the career's main menu).
  const std::vector<uint8_t> b = s_.vfs.read("common/etc/TeamColor.bin");
  for (size_t i = 0; i + 16 <= b.size(); i += 16) colours_[uint32_t(b[i] | b[i + 1] << 8)] = {b[i + 4], b[i + 5], b[i + 6]};
}

std::string CareerScreens::month_name(int month, int year) const { return s_.names.text(kMonthOfYear, {std::to_string(year), s_.names.text(kJanuary + uint32_t(month) - 1)}); }
std::string CareerScreens::date(view::Day d) const { return d ? s_.names.text(kDate, {std::to_string(d.year), std::to_string(d.month), std::to_string(d.day)}) : ""; }

std::string CareerScreens::club(uint32_t team) const { return team == kNoTeam ? "" : s_.names.team(team); }

bool CareerScreens::managed(uint32_t team) const {
  if (world().mode.kind != pes::ml::World::Mode::Kind::career) {   // of several people each
    const pes::ml::Team* t = team == kNoTeam ? nullptr : world().team_of(team);
    return t && t->user;
  }
  const view::ManagerView m = view::manager_view(world());
  return team != kNoTeam && (team == m.club || team == m.nation);
}

pes::screens::Manager CareerScreens::manager(pes::ui::Library& lib, uint16_t coach) const {
  const uint32_t id = world().coaches.at(coach).id;
  const bool own = id == pes::ml::kManagerCoachId;
  const auto& job = world().job;
  pes::screens::Manager m;
  m.name = own ? s_.manager : s_.names.coach(id).name;
  m.own_figure = own && job.figure != 0;
  m.picture = m.own_figure ? pes::screens::manager_picture(job.figure) : pes::screens::coach_picture(lib, id);
  m.country = !own ? s_.names.coach(id).country : job.country == pes::ml::kNoCountry ? 0 : job.country;
  if (m.country) m.country_name = s_.names.country(m.country);
  return m;
}

pes::menu::CareerDay CareerScreens::day() const {
  const view::CalendarView c = view::calendar_view(world());
  pes::menu::CareerDay d;
  constexpr uint16_t kSeasonEnds = 25;   // an event of the calendar; it goes before a match (0x140C907F0)
  if (pes::ml::calendar_has_event(world(), kSeasonEnds, world().date)) d.kind = pes::menu::CareerDay::Kind::season_end;
  else if (c.match) d.kind = pes::menu::CareerDay::Kind::match_day;
  d.transfer_deadline = c.deadline_hours > 0;
  d.nation_plays = d.kind == pes::menu::CareerDay::Kind::match_day && world().team_of(c.match->home) && world().team_of(c.match->home)->national;
  return d;
}

pes::screens::CareerMenuContent CareerScreens::menu() const {
  const pes::ml::World& w = world();
  const view::ManagerView m = view::manager_view(w);
  const uint32_t own = m.club != kNoTeam ? m.club : m.nation;
  pes::screens::CareerMenuContent c;
  c.team = number_of(day().nation_plays ? m.nation : own);   // on such a day the page has the nation's badge and colour, and all else of the club
  c.followed = number_of(own);
  c.national = m.club == kNoTeam && m.nation != kNoTeam;
  if (const auto colour = colours_.find(c.team); colour != colours_.end()) c.colour = colour->second;
  if (own != kNoTeam) {
    c.hashtag = s_.names.text(kHashtag, {club(own)});
    c.followers = grouped(view::finance_view(w).followers);
  }
  // One remark a day: the original draws another each time the menu is built, from the career's own generator, which a page must not move here (S1b-M8).
  pes::competition::Xorshift128 draws{{w.date, 362436069, 521288629, 88675123}};
  if (const auto diary = pes::ml::diary_line(w, s_.tables, draws)) c.diary = s_.names.line(w, *diary, s_.manager);
  for (const auto& n : w.news) {
    std::string text = s_.names.line(w, n.body, s_.manager);
    if (n.quote.text != 0) text += " " + s_.names.line(w, n.quote, s_.manager);
    pes::screens::CareerMenuContent::News shown{s_.names.line(w, n.title, s_.manager), std::move(text), "", {}, {}};
    using Picture = pes::ml::NewsPicture;
    if (n.picture == Picture::kCompetition) {   // 0x140CD4E40
      const auto reg = w.reg_words.find(n.reg);
      const int kind = reg == w.reg_words.end() ? 0 : reg->second.kind;
      shown.picture = kind == 8 ? "mainMenu-compe-acl" : kind >= 100 && kind <= 102 ? "mainMenu-compe-icc" : "mainMenu-compe-pes";
      if (shown.picture == "mainMenu-compe-pes") shown.competition = uint32_t(n.reg);
    } else {
      // Placeholder PH-N1 (docs/s1b-obligations.md, section 10) for every picture but kTeam: the original builds a scene with the player in 3D there. A club's
      // badge is what it shows for these stories itself in "Become a Legend" (0x141275C80).
      shown.picture = "mainMenu-compe-pes";
      shown.team = number_of(n.team != kNoTeam ? n.team : own);
    }
    c.news.push_back(std::move(shown));
  }
  if (m.league) {
    const auto rows = view::table_view(w, *m.league).rows;
    const auto at = std::find_if(rows.begin(), rows.end(), [&](const auto& r) { return r.team == own; });
    for (size_t i = pes::screens::ranking_window(rows.size(), size_t(at - rows.begin())); i < rows.size() && c.ranking.size() < pes::screens::kRankingRows; ++i)
      c.ranking.push_back({rows[i].place ? std::to_string(rows[i].place) : "-", number_of(rows[i].team), club(rows[i].team), std::to_string(rows[i].points)});
  }

  // Four matches, the first of them on the last match day up to today (0x14157B300).
  std::vector<view::MatchView> all = view::manager_matches(w, true);
  const std::vector<view::MatchView> ahead = view::manager_matches(w, false);
  const size_t next = all.size();
  all.insert(all.end(), ahead.begin(), ahead.end());
  const view::Day today = view::day_of(w.date);
  size_t first = 0;
  for (size_t i = 0; i < all.size(); ++i) if (all[i].day <= today) first = i;
  first = std::min(first, all.size() - std::min<size_t>(all.size(), 4));
  for (size_t i = first; i < all.size() && c.matches.size() < 4; ++i) {
    const view::MatchView& x = all[i];
    auto& out = c.matches.emplace_back();
    out.competition = s_.names.competition_picture(x.competition);
    out.home = number_of(x.home);
    out.away = number_of(x.away);
    if (x.hour >= 0) out.time = s_.names.text(kTime, {std::to_string(x.hour), std::to_string(std::max(x.minute, 0))});
    const int ground = x.stadium ? x.stadium : x.home != kNoTeam ? view::team_view(w, x.home).stadium : 0;
    if (ground > 0) out.stadium = s_.names.stadium(ground);
    out.date = date(x.day);
    out.next = i == next;
    if (!x.goals) continue;
    auto& score = out.score.emplace();
    score.home = std::to_string(x.goals->home + x.goals->et_home);
    score.away = std::to_string(x.goals->away + x.goals->et_away);
    if (x.goals->pen_home != x.goals->pen_away) score.penalties = {std::to_string(x.goals->pen_home), std::to_string(x.goals->pen_away)};
  }
  return c;
}

std::vector<pes::screens::ResultsView::Match> CareerScreens::results(const std::vector<view::TieView>& ties) const {
  using End = view::TieView::End;
  std::vector<pes::screens::ResultsView::Match> out;
  for (const view::TieView& x : ties) {
    auto& row = out.emplace_back();
    row.home = number_of(x.teams[0]);
    row.away = number_of(x.teams[1]);
    row.home_name = club(x.teams[0]);
    row.away_name = club(x.teams[1]);
    row.own = {managed(x.teams[0]), managed(x.teams[1])};
    row.two_legs = x.two_legs;
    if (x.legs.empty()) continue;
    const auto pair = [](const view::TieView::Goals& g) { return pes::screens::ResultsView::Match::Pair{std::to_string(g[0]), std::to_string(g[1])}; };
    row.goals = pair(x.total());
    if (x.two_legs) for (const auto& leg : x.legs) row.legs.push_back(pair(leg));
    row.extra_time = x.end == End::extra_time || x.end == End::extra_time_away_goals || x.end == End::penalties;
    if (x.end == End::penalties) row.penalties = pair(x.penalties);
    if (x.two_legs && (x.end == End::penalties || x.end == End::away_goals || x.end == End::extra_time_away_goals)) row.ahead = x.winner;
  }
  return out;
}

pes::screens::TournamentView::Contents CareerScreens::tree(const view::TreeView& t) const {
  pes::screens::TournamentView::Contents c;
  const auto pair = [](const view::TieView::Goals& g) { return pes::screens::TournamentView::Pair{std::to_string(g[0]), std::to_string(g[1])}; };
  for (const uint32_t team : t.teams) c.teams.push_back({number_of(team), club(team), managed(team), team != kNoTeam});
  for (const auto& x : t.ties)
    c.ties.push_back({x.column, x.team, {x.tie.teams[0] != kNoTeam, x.tie.teams[1] != kNoTeam}, x.tie.winner, x.winner_out, pair(x.tie.total())});
  for (const auto& [from, to] : {std::pair{&t.final, &c.final}, std::pair{&t.third, &c.third}}) {
    if (!*from) continue;
    const view::TieView& x = **from;
    auto& card = to->emplace(pes::screens::TournamentView::Card{{number_of(x.teams[0]), number_of(x.teams[1])}, {}, x.winner});
    if (x.end != view::TieView::End::open) card.goals = pair(x.total());
  }
  c.third_place_match = t.third_place_match;
  return c;
}

std::vector<pes::screens::RankingView::Row> CareerScreens::ranking(const view::TableView& table) const {
  std::vector<pes::screens::RankingView::Row> out;
  for (const auto& r : table.rows) {
    const auto n = [](int x) { return std::to_string(x); };
    out.push_back({r.place ? n(r.place) : "-", number_of(r.team), club(r.team), {n(r.points), n(r.wins), n(r.draws), n(r.losses), n(r.goals_for), n(r.goals_against), n(r.goals_for - r.goals_against)},
                   managed(r.team)});
  }
  return out;
}

std::vector<pes::screens::ScheduleDay> CareerScreens::schedule(const std::vector<view::ScheduleDayView>& season) const {
  using Day = pes::screens::ScheduleDay;
  // The picture of an event, by its number from 1 on: the original's table, read from its data on the PlayStation 4 (0x32B9ACC); five pictures of it are on
  // captured pages of the PC.
  static constexpr std::array<uint8_t, 55> kIcons{2, 3, 3, 3, 3, 3, 3, 3, 3, 0, 0, 6, 5, 2, 2, 2, 2, 2, 2, 2, 9, 9, 2, 0, 2, 5, 4, 4, 4, 4, 0, 2,
                                                  1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 2, 4, 0, 0, 0, 0, 0, 9, 9};
  std::vector<Day> out;
  for (const view::ScheduleDayView& x : season) {
    Day& d = out.emplace_back();
    d.day = x.day.day;
    d.month = month_name(x.day.month, x.day.year);
    if (x.match) {
      d.kind = Day::Kind::match;
      d.icon = Day::Icon::competition;
      if (x.ball != view::ScheduleDayView::Ball::none) d.icon = x.ball == view::ScheduleDayView::Ball::nations ? Day::Icon::match_nation : Day::Icon::match_club;
      d.competition = s_.names.competition_picture(x.match->competition);
      d.teams = {number_of(x.match->home), number_of(x.match->away)};
      d.names = {club(x.match->home), club(x.match->away)};
      d.text = s_.names.competition(x.match->competition);
      if (x.round.text) d.text += " " + s_.names.line(world(), x.round, s_.manager);
      if (const auto& g = x.match->goals) d.goals = {{std::to_string(g->home + g->et_home), std::to_string(g->away + g->et_away)}};
    } else if (x.event) {
      d.kind = Day::Kind::event;
      if (size_t(x.event) <= kIcons.size()) d.icon = Day::Icon(kIcons[size_t(x.event) - 1]);
      if (x.text.text) d.text = s_.names.line(world(), x.text, s_.manager);
    } else if (x.expected) {
      d.kind = Day::Kind::event;
      d.icon = Day::Icon::competition;
      d.competition = s_.names.competition_picture(*x.expected);
      d.text = s_.names.competition(*x.expected);
      if (x.round.text) d.text += " " + s_.names.line(world(), x.round, s_.manager);
    }
  }
  return out;
}

pes::screens::CalendarContent CareerScreens::calendar(uint32_t from, uint32_t to) const {
  using Content = pes::screens::CalendarContent;
  using Picture = pes::screens::CalendarPicture;
  const std::vector<view::ScheduleDayView> season = view::season_schedule(world(), s_.tables.competitions);
  const std::vector<pes::screens::ScheduleDay> shown = schedule(season);
  const long n = long(season.size());
  const auto row = [&](uint32_t date) {
    const view::Day day = view::day_of(date);
    for (long i = 0; i < n; ++i) if (season[size_t(i)].day.month == day.month && season[size_t(i)].day.day == day.day) return i;
    return 0L;
  };
  const auto ring = [&](long i) { return size_t((i % n + n) % n); };
  const long today = row(to);
  Content c;
  c.passed = ring(today - row(from));
  if (c.passed > Content::kMost) c.passed = 1;   // as the original, which has room for no more
  const long first = today - long(c.passed);
  const auto picture = [&](long i) {
    const view::ScheduleDayView& v = season[ring(i)];
    const pes::screens::ScheduleDay& d = shown[ring(i)];
    Picture p{Picture::Kind::none, 0, d.text, 0, d.teams, d.names};
    if (v.match) {
      p.kind = Picture::Kind::match;
      p.competition = d.competition;
      // A meeting of rivals has its own (0x140B01A90), but not in these competitions: read in the program of the PlayStation 4 (0xDAEC80), the PC's
      // copy is not read.
      static constexpr std::array<uint32_t, 8> kSame{2, 3, 5, 6, 7, 8, 48, 91};
      const bool same = std::find(kSame.begin(), kSame.end(), p.competition) != kSame.end();
      p.ground = !same && view::rivals(world(), s_.tables.competitions, v.match->home, v.match->away) ? 6 : 5;
    } else if (v.event >= 33 && v.event <= 40) {   // the draws of the two European cups and of the Asian one (0x140CAE7F0)
      static constexpr std::array<uint8_t, 8> kDrawOf{2, 2, 3, 2, 3, 2, 3, 8};
      p.kind = Picture::Kind::draw;
      p.ground = 5;
      p.competition = kDrawOf[size_t(v.event) - 33];
    } else if (v.event) {
      p.kind = Picture::Kind::event;
      switch (v.event) {
        case 2: case 9: p.ground = 1; break;
        case 13: case 26: p.ground = 14; break;
        case 12: p.ground = 15; break;
        case 27: case 28: case 29: case 30: case 48: p.ground = 4; break;
        case 21: case 22: p.ground = 3; break;
        default: break;
      }
    }
    return p;
  };
  for (long i = 0; i < long(Content::kLead + c.passed + 2 * Content::kSheet); ++i) {
    const long at = first - long(Content::kLead) + i;
    const view::ScheduleDayView& v = season[ring(at)];
    Content::Day& d = c.days.emplace_back();
    d.day = v.day.day;
    if (at >= 0 && at < n) {   // the days of another season stand without what is on them
      d.icon = shown[size_t(at)].icon;
      d.competition = shown[size_t(at)].competition;
    }
    d.title = month_name(v.day.month, v.day.year + (at >= n) - (at < 0));   // the days around the season's own are of the seasons beside it
    if (v.window) d.title += " / " + s_.names.text(kTransferWindow);
  }
  c.first = picture(first);
  c.last = picture(today);
  c.last_comes_late = season[size_t(today)].until_reached;
  return c;
}

std::vector<pes::screens::MailRow> CareerScreens::mails(const std::vector<size_t>& box) const {
  std::vector<pes::screens::MailRow> out;
  for (const size_t at : box) {
    const pes::ml::MailboxItem& i = world().mailbox[at];
    const auto line = [&](const pes::ml::TextLine& l) { return s_.names.line(world(), l, s_.manager, mail_players(i.mail)); };
    out.push_back({line(mail_title(s_.tables, i.mail)), line(mail_sender(s_.tables, i.mail)), date(view::day_of(i.sent)), i.unread});
  }
  return out;
}

pes::screens::MailBody CareerScreens::mail(size_t position) const {
  const pes::ml::MailboxItem& i = world().mailbox[position];
  pes::screens::MailBody b;
  if (!i.report.empty()) {
    for (const pes::ml::TextLine& l : training_report_text(i.report)) b.text += (b.text.empty() ? "" : "\n") + s_.names.line(world(), l, s_.manager);
    return b;
  }
  for (const pes::ml::TextLine& l : talks_text(s_.tables, i.mail)) b.text += (b.text.empty() ? "" : "\n\n") + s_.names.line(world(), l, s_.manager);
  if (!b.text.empty()) return b;
  if (i.month.empty()) {
    b.text = s_.names.line(world(), mail_body(s_.tables, i.mail), s_.manager, mail_players(i.mail));
    return b;
  }
  b.month = s_.names.text(kMonthList, {s_.names.text(kJanuary + uint32_t(view::day_of(i.sent).month) - 1)});
  for (const pes::ml::MonthEntry& e : i.month) {
    const view::Day d = view::day_of(e.date);
    std::string words;
    for (const pes::ml::TextLine& t : month_entry_text(world(), e)) words += (words.empty() ? "" : " ") + s_.names.line(world(), t, s_.manager);
    b.days.emplace_back(s_.names.text(kMonthDay, {std::to_string(d.month), std::to_string(d.day)}), words);
  }
  return b;
}

std::vector<pes::screens::CategoryListView::Row> CareerScreens::categories(const std::vector<int>& list) const {
  std::vector<pes::screens::CategoryListView::Row> out;
  for (const int c : list) {
    const view::CategoryName name = view::category_name(c);
    out.push_back({name.country ? s_.names.country(name.country) : s_.names.text(name.text), c});
  }
  return out;
}

std::vector<pes::screens::CompetitionName> CareerScreens::competitions(const std::vector<view::ListedCompetition>& list) const {
  std::vector<pes::screens::CompetitionName> out;
  for (const auto& c : list) out.push_back({c.whole ? s_.names.whole_competition(c.competition) : s_.names.competition(c.competition), s_.names.competition_picture(c.competition)});
  return out;
}

std::vector<pes::screens::CompetitionListView::Team> CareerScreens::teams(const std::vector<uint32_t>& list) const {
  std::vector<pes::screens::CompetitionListView::Team> out;
  for (const uint32_t t : list) out.push_back({club(t), number_of(t)});
  return out;
}

pes::screens::Opponent CareerScreens::opponent(const view::MatchView& match) const {
  const view::ManagerView m = view::manager_view(world());
  const uint32_t team = match.home == m.club || match.home == m.nation ? match.away : match.home;
  const view::StrengthView s = view::strength_view(world(), s_.tables.development, team);
  pes::screens::Opponent o{number_of(team), club(team), {s.forwards, s.midfield, s.defence}, s.stars, "", ""};
  const auto place = [&](int n) { return s_.names.text(kRank, {std::to_string(n)}); };
  if (const int rank = view::club_rank(world(), team)) o.rank = place(rank);
  for (const auto& r : view::table_view(world(), match.competition).rows) if (r.team == team && r.played) o.place = place(r.place);
  return o;
}

}  // namespace pes::platform
