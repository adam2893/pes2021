// Builds a menu screen of the original from the player's own game files and writes what it draws (offline tool; output
// stays in private-reference). usage:
//   ui_screen <screen> [--frame N (frames since the focus came)] [--png out.png] [--scale S] [--jsonl out.jsonl] [--list out.pul] [--boxes] [--tree] [--set path=text ...]
//     screens: lineup (Choose Lineup Type), main (main menu), ml (its Master League page), kickoff (its Kick Off page),
//     below (what lies under the main menu; --frame counts from the press of the button), career (the main menu of a career, before the
//     first match), career_list (the same with the first tab's list open),
//     career_question (the question that "Skip Match" asks), load, save, save_again (the lists of saves),
//     mail (the mailbox on the first day), negotiations (its six tiles), negotiation_sale, negotiation_bid (its lists "My Team" and "Other Teams"), negotiation_menu (a player's menu in the first), negotiation_policy, negotiation_refused, negotiation_role (its windows), offer_transfer, offer_renewal (the conditions of an offer), schedule, schedule_match (the season by day, on 1 August and on the first match day), fixtures (that round before it is played),
//     promotion (clubs that change places between two divisions; --frame is the moment)
//     calendar (the days from 27 to 29 August going by; --frame is the moment)
//     categories, competitions (the lists of competitions), competitions_question, competitions_league (the second with its question),
//     group_asia, group_euro (a group of the cups with a look of their own), results (a round's matches), table, table_before (the league's table after the round and before it)
//   ui_screen walk <saves folder> <keys> [same options, --background <footballer><colours>]: the menu program itself, operated by keys (up, down, left, right, take, back, y, x, turn, trigger, wait = none, separated by commas,
//     one a second from the second one on); the picture is of --frame pictures after the last key; =<file> among the keys writes the draws of that moment
//   ui_screen movie <package path[,path...]> <movie> [same options] [--play path=label ...]
//     --tree: the parts of the layout with their classes, settings and labels (length: label@frame)
// $PES_DATA = the game's Data folder. The .jsonl has one draw per line in the form of the captures' files, for
// src/tools/ui_compare.py. Texts and pictures that the game's program chooses are set here and nowhere else.
#include <zlib.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <span>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "pc/career_names.h"
#include "menu_app.h"
#include "ml/career_texts.h"
#include "screens/career_menu_view.h"
#include "screens/competition_pages.h"
#include "screens/club_pages_view.h"
#include "screens/promotion_view.h"
#include "screens/dialog_view.h"
#include "screens/emblems.h"
#include "screens/lineup_type_view.h"
#include "screens/list_dialog_view.h"
#include "screens/policy_view.h"
#include "screens/player_search_view.h"
#include "screens/settings_view.h"
#include "screens/management_view.h"
#include "screens/money_view.h"
#include "screens/scouting_view.h"
#include "screens/search_dialogs.h"
#include "screens/role_view.h"
#include "screens/staff_report_view.h"
#include "screens/competition_lists.h"
#include "screens/mail_view.h"
#include "screens/negotiation_view.h"
#include "screens/offers_view.h"
#include "screens/offer_view.h"
#include "screens/player_list_view.h"
#include "screens/team_wheel_view.h"
#include "screens/training_view.h"
#include "screens/tiles_view.h"
#include "screens/game_plan_view.h"
#include "screens/main_menu_view.h"
#include "screens/save_list_view.h"
#include "screens/calendar_view.h"
#include "screens/schedule_view.h"
#include "ui/raster.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"
#include "ui/text.h"
#include "vfs/mods.h"
#include "vfs/vfs.h"
#include "ui_trial/list_file.h"

using namespace pes::ui;
namespace afp = pes::afp;

namespace {

struct Layer { Scene scene; uint32_t frame; };
using Layers = std::vector<Layer>;

std::string text_of(Library& lib, uint32_t number) {
  const auto t = lib.text(number);
  if (!t) throw std::runtime_error("no text " + std::to_string(number));
  return std::string(*t);
}

constexpr uint32_t kAtRest = 1000;   // a frame at which every movement in has ended
// The same for the main menu, at the start of a round of the glow: 6 pictures from "cursorOver" to "loopStart", then rounds of 84;
// on a page behind it the rounds are 90 and begin at "cursorOver" itself.
constexpr uint32_t kAnderlecht = 174, kGent = 1196, kCharleroi = 2010, kLeague = 111, kCup = 112, kCupClub = 5193;   // clubs, and the emblem numbers of the competitions
constexpr uint32_t kTopGlow = 6 + 12 * 84, kSubGlow = 12 * 90;

DrawList lineup(Library& lib, uint32_t frame, SceneReport& report) {
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(pes::screens::LineupTypeView(lib, 0).draw(frame, &report));
  add(header(lib).draw(kAtRest, &report));
  add(footer(lib, {{kConfirmButton, text_of(lib, 0x6C0023)}, {kReturnButton, text_of(lib, 0x6C0029)}}, &report));
  return made;
}

// The main menu as the captures show it: at rest, the glow of the focus running for `glow` pictures (0 = the glow's first).
// `main`: the first visit with its news; `ml`: the page of Master League with nothing to continue; `kickoff`: the page of Kick Off (no capture).
DrawList main_menu(Library& lib, const std::string& which, uint32_t glow, SceneReport& report) {
  const bool below = which == "below", sub = which != "main" && !below;
  pes::menu::MainMenu menu([](const pes::menu::MainChoice& c) { return pes::menu::can_be_taken(c, false); });
  if (sub) {
    const auto page = menu.page();
    for (size_t i = 0; i < page.size(); ++i) if (which == "ml" && page[i]->text == 60948637) menu.set_focus(i);   // Master League
    menu.confirm();
  }
  std::optional<pes::screens::MainMenuView::Notice> news;
  if (!sub) news = {0, pes::menu::kLocalMatch, 0x3A20119, 0xC80189, 0xC8018C};
  pes::screens::MainMenuView view(lib, menu, {.footballer = sub ? 2 : 0}, 0, news);
  if (below) {
    for (int i = 0; !view.is_below() && i < 9; ++i) view.move({pes::ui::Direction::down}, kTopGlow);
    if (!view.is_below()) throw std::runtime_error("no way down");
  }
  return view.draw((sub ? kSubGlow : kTopGlow) + glow, &report);
}

// The career's main menu with what stood on it when the original was captured (22 August 2020 of a career with Anderlecht).
void career_menu(Library& lib, uint32_t frame, const std::string& which, DrawList& made, SceneReport& report) {
  using pes::menu::CareerMenu;
  const bool question = which == "career_question", list = which == "career_list" || question;
  pes::menu::CareerDay day;
  day.kind = pes::menu::CareerDay::Kind::match_day;
  CareerMenu menu(pes::menu::career_tabs(day), [](uint8_t) { return true; }, [](uint8_t id) { return id == 6 || id == pes::menu::CareerEntry::messages; });
  if (!list) menu.focus_panel(CareerMenu::Panel::diary);
  pes::screens::CareerMenuContent c;
  c.team = kAnderlecht;
  c.colour = {82, 50, 144};
  c.hashtag = "#ANDERLECHT";
  c.followers = "385,479";
  c.diary = "Manager GUARDIOLA Certain, \"Title Is Ours\"";
  c.news.push_back({"Looking Forward to the Match Against GENT",
                    "ANDERLECHT's M. KANA made a few comments ahead of the match against GENT:  \"We've been training really well. I think we're going to do well.\""});
  for (const auto& [team, name] : std::initializer_list<std::pair<uint32_t, const char*>>{{kAnderlecht, "ANDERLECHT"}, {kGent, "GENT"}, {kCharleroi, "SPORTING CHARLEROI"},
           {5194, "SINT-TRUIDEN"}, {5195, "WAASLAND-BEVEREN"}, {5191, "ANTWERP"}, {5192, "KV OOSTENDE"}, {1197, "STANDARD LI\u00c8GE"}, {2013, "KORTRIJK"}, {2019, "ZULTE-WAREGEM"}})
    c.ranking.push_back({"-", team, name, "0"});
  c.matches = {{kLeague, kAnderlecht, kGent, "17:00", "Rose Park Stadium", "8/22/2020", {}, true},
               {kLeague, kCharleroi, kAnderlecht, "18:00", "Rose Park Stadium", "8/29/2020", {}, false},
               {kCup, kCupClub, kAnderlecht, "19:00", "Village Road", "9/9/2020", {}, false},
               {kCup, kAnderlecht, kCupClub, "20:00", "Rose Park Stadium", "9/12/2020", {}, false}};
  made = moving_background(lib).draw(0, &report);
  pes::screens::CareerMenuView view(lib, menu, c, 0);
  if (list) { view.confirm(0); for (int i = 0; i < 3; ++i) view.move({Direction::down, true}, question ? 0 : 72); }   // when the focus moved there, from the phase of its glow in the captures
  DrawList d = view.draw(kSubGlow + frame, &report, question);
  made.insert(made.end(), d.begin(), d.end());
  if (question) {
    d = pes::screens::DialogView(lib, {"", text_of(lib, 0x11101B3), {{text_of(lib, 0x6C0029)}, {text_of(lib, 0x1900FC)}}}, 88).draw(kSubGlow + frame, &report);
    made.insert(made.end(), d.begin(), d.end());
  }
  d = footer(lib, view.hints(), &report);
  made.insert(made.end(), d.begin(), d.end());
}

// The lists of saves as captured: `load` and `save_again` with one career in the first of twenty places, `save` with none.
DrawList saves(Library& lib, const std::string& which, uint32_t glow, SceneReport& report) {
  using pes::screens::SaveRow;
  std::vector<SaveRow> rows(20, which == "load" ? SaveRow{SaveRow::Picture::none, {text_of(lib, 0xF90022)}} : SaveRow{SaveRow::Picture::fresh, {text_of(lib, 0x280002)}});
  if (which != "save") rows[0] = {SaveRow::Picture::career, {"ANDERLECHT / Jupiler Pro League", "8/1/2020", "Jupiler Pro League"}};
  const pes::screens::SaveListView view(lib, text_of(lib, which == "load" ? 0x6D0004 : 0x6D0005), rows, 0, 0);
  DrawList made = moving_background(lib).draw(0, &report);
  for (DrawList d : {header(lib).draw(kAtRest, &report), view.draw(kSubGlow + glow, &report), footer(lib, view.hints(), &report)}) made.insert(made.end(), d.begin(), d.end());
  return made;
}

// The clubs of the captured career's league in the order of its own list.
const std::vector<std::pair<uint32_t, const char*>> kLeagueClubs{{kAnderlecht, "ANDERLECHT"}, {kGent, "GENT"}, {kCharleroi, "SPORTING CHARLEROI"}, {5194, "SINT-TRUIDEN"}, {5195, "WAASLAND-BEVEREN"},
    {5191, "ANTWERP"}, {5192, "KV OOSTENDE"}, {1197, "STANDARD LI\u00c8GE"}, {2013, "KORTRIJK"}, {2019, "ZULTE-WAREGEM"}, {5190, "KAS EUPEN"}, {2009, "CERCLE BRUGGE"}, {5193, "ROYAL EXCEL MOUSCRON"},
    {269, "CLUB BRUGGE"}, {1195, "GENK"}, {1200, "MECHELEN"}};

// The league's first round and its table as captured, before (`table_before`) and after it.
DrawList round_page(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using namespace pes::screens;
  const std::map<uint32_t, const char*> clubs(kLeagueClubs.begin(), kLeagueClubs.end());
  const bool results = which == "results", fixtures = which == "fixtures", before = which == "table_before";
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(competition_head(lib, kLeague, before ? "Jupiler Pro League" : "Regular season").scene.draw(kAtRest, &report));
  if (results) {
    std::vector<ResultsView::Match> matches;
    for (const auto& [home, away, h, a] : std::initializer_list<std::tuple<uint32_t, uint32_t, const char*, const char*>>{{kAnderlecht, kGent, "0", "4"}, {1195, kCharleroi, "3", "1"},
             {269, 5194, "1", "0"}, {5193, 5195, "2", "2"}, {2009, 5191, "0", "0"}, {5190, 5192, "0", "0"}, {2019, 1197, "0", "0"}, {1200, 2013, "3", "1"}})
      matches.push_back({home, away, clubs.at(home), clubs.at(away), {{h, a}}, false, {}, {home == kAnderlecht, false}});
    add(ResultsView(lib, "Matchday 1", matches).draw(kSubGlow + frame, &report));
  } else if (fixtures) {
    std::vector<ResultsView::Match> matches;
    for (const auto& [home, away] : {std::pair{kAnderlecht, kGent}, {1195u, kCharleroi}, {269u, 5194u}, {5193u, 5195u}}) matches.push_back({home, away, clubs.at(home), clubs.at(away), {}, false, {}, {home == kAnderlecht, false}});
    add(ResultsView(lib, "Matchday 1", matches, ResultsView::Turned{1, 2}).draw(kSubGlow + frame, &report));
  } else {
    std::vector<RankingView::Row> rows;
    if (before) {
      for (const auto& [t, name] : kLeagueClubs)
        rows.push_back({"-", t, name, {"0", "0", "0", "0", "0", "0", "0"}, t == kAnderlecht});
    } else {
      for (const auto& [place, t, goals, against] : std::initializer_list<std::tuple<int, uint32_t, int, int>>{{1, kGent, 4, 0}, {2, 1195, 3, 1}, {2, 1200, 3, 1}, {4, 269, 1, 0}, {5, 5195, 2, 2},
               {6, 5193, 2, 2}, {7, 1197, 0, 0}, {7, 2009, 0, 0}, {7, 2019, 0, 0}, {7, 5190, 0, 0}, {7, 5191, 0, 0}, {7, 5192, 0, 0}, {13, 5194, 0, 1}, {14, kCharleroi, 1, 3}, {14, 2013, 1, 3}, {16, kAnderlecht, 0, 4}}) {
        const auto n = [](int x) { return std::to_string(x); };
        const int d = goals - against;
        rows.push_back({n(place), t, clubs.at(t), {n(d > 0 ? 3 : d == 0), n(d > 0), n(d == 0), n(d < 0), n(goals), n(against), n(d)}, t == kAnderlecht});
      }
    }
    add(RankingView(lib, rows).draw(kSubGlow + frame, &report));
  }
  const auto hint = results ? pes::ui::ButtonHint{pes::ui::kConfirmButton, text_of(lib, 0x1B0000)} : before || fixtures ? pes::ui::ButtonHint{pes::ui::kReturnButton, text_of(lib, 0x6C0029)} : pes::ui::ButtonHint{pes::ui::kConfirmButton, text_of(lib, 0x6C0023)};
  add(footer(lib, {hint}, &report));
  return made;
}

// A group of the Asian champions' cup, which has a layout of its own, and one of the European championship with its own flags (August 2023 in the lab's career).
DrawList group_page(Library& lib, bool asian, uint32_t frame, SceneReport& report) {
  using namespace pes::screens;
  const auto made_of = [&](const pes::ui::PageHead& head, const GroupView& view, bool named) {
    DrawList made = head.backdrop->draw(frame, &report);
    const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
    if (named) add(head.scene.draw(kAtRest, &report));
    add(view.draw(kSubGlow + frame, &report));
    add(footer(lib, {{pes::ui::kReturnButton, text_of(lib, 0x6C0029)}}, &report));
    return made;
  };
  if (asian) {
    const std::vector<RankingView::Row> rows{{"1", 66885, "AL AHLI SAUDI", {"13", "4", "1", "1", "10", "2", "8"}}, {"1", 200, "WE UNITED", {"13", "4", "1", "1", "7", "2", "5"}},
                                             {"3", 67112, "ESTEGHLAL", {"4", "1", "1", "4", "5", "13", "-8"}}, {"4", 70489, "AL WAHDA", {"4", "1", "1", "4", "3", "8", "-5"}}};
    return made_of(competition_head(lib, 8, ""), GroupView::asian(lib, "Group A", rows, 1, 8), false);
  }
  const auto head = competition_head(lib, 33, "UEFA EURO 2020\xE2\x84\xA2");
  lib.european_flags = head.european;
  std::vector<RankingView::Row> rows;
  for (const auto& [team, name] : {std::pair{7u, "SPAIN"}, {19u, "POLAND"}, {24u, "CROATIA"}, {16u, "NORWAY"}}) rows.push_back({"-", team, name, {"0", "0", "0", "0", "0", "0", "0"}, team == 7});
  return made_of(head, GroupView(lib, "Group D", rows, 4, 6), true);
}

// The schedule of the captured career: on 1 August 2020, and on the day of the first match.
DrawList schedule_page(Library& lib, bool match_day, uint32_t frame, SceneReport& report) {
  using pes::screens::ScheduleDay;
  using Kind = ScheduleDay::Kind;
  using Icon = ScheduleDay::Icon;
  std::vector<ScheduleDay> days;
  const auto event = [&](size_t at, Icon icon, const char* text) { days[at].kind = Kind::event; days[at].icon = icon; days[at].text = text; };
  const auto match = [&](size_t at, uint32_t home, const char* h, uint32_t away, const char* a) {
    days[at].kind = Kind::match; days[at].icon = Icon::competition; days[at].competition = kLeague; days[at].teams = {home, away}; days[at].names = {h, a};
  };
  static const std::array<std::pair<const char*, int>, 12> months{{{"July 2020", 31}, {"August 2020", 31}, {"September 2020", 30}, {"October 2020", 31}, {"November 2020", 30}, {"December 2020", 31},
                                                                   {"January 2021", 31}, {"February 2021", 28}, {"March 2021", 31}, {"April 2021", 30}, {"May 2021", 31}, {"June 2021", 30}}};
  for (const auto& [month, length] : months) for (int d = 1; d <= length; ++d) days.push_back({.month = month, .day = d});
  event(25, Icon::info, "National Team Ranking Update");
  if (!match_day) event(31, Icon::negotiation, "Negotiation Day");
  event(51, Icon::international, "National Team Squad Announcement");
  event(57, Icon::record, "Europe Best Player Award Announcement");
  event(61, Icon::negotiation, "Last Day of the Transfer Window");
  match(52, kAnderlecht, "ANDERLECHT", kGent, "GENT");
  match(59, kCharleroi, "SPORTING CHARLEROI", kAnderlecht, "ANDERLECHT");
  days[52].text = "Regular season Matchday 1";
  pes::screens::ScheduleView view(lib, days, match_day ? 52 : 31);
  view.opponent(match_day ? std::optional<pes::screens::Opponent>({kGent, "GENT", {73, 74, 71}, 3.5f, "Rank: 95", ""}) : std::nullopt);
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  add(view.draw(kSubGlow + frame, &report));
  std::vector<ButtonHint> hints;
  if (match_day) hints.push_back({kConfirmButton, "Confirm"});
  hints.push_back({kReturnButton, "Return"});
  add(footer(lib, hints, &report));
  return made;
}

// The passing days of the captured career: from the stop on 27 August to the match of the 29th. The moment is the frame.
DrawList calendar_page(Library& lib, uint32_t frame, SceneReport& report) {
  using Icon = pes::screens::ScheduleDay::Icon;
  using Kind = pes::screens::CalendarPicture::Kind;
  pes::screens::CalendarContent c;
  c.passed = 2;
  for (int day = 25; day < 25 + 28; ++day) c.days.push_back({.day = day > 31 ? day - 31 : day, .title = "August 2020 / Transfer Window"});
  c.days[2].icon = Icon::record;
  c.days[4].icon = Icon::competition;
  c.days[4].competition = kLeague;
  c.days[6].icon = Icon::negotiation;
  c.first = {.kind = Kind::event, .ground = 4, .text = "Europe Best Player Award Announcement"};
  c.last = {.kind = Kind::match, .ground = 5, .text = "Regular season Matchday 2", .competition = kLeague, .teams = {kCharleroi, kAnderlecht}, .names = {"SPORTING CHARLEROI", "ANDERLECHT"}};
  const pes::screens::CalendarView view(lib, c, 0);
  DrawList made = moving_background(lib).draw(0, &report);
  const DrawList page = view.draw(frame, &report);
  made.insert(made.end(), page.begin(), page.end());
  return made;
}

// The bar over the pages of the captured career on 16 August.
void add_budgets(DrawList& page, Library& lib, SceneReport& report, const char* transfers = "\xC2\xA5 2,742,500,000", const char* salaries = "\xC2\xA5 135,600,000") {
  const DrawList bar = information_bar(lib, "8/16/2020", {{text_of(lib, 1639046), transfers}, {text_of(lib, 1639047), salaries}}).draw(kAtRest, &report);
  page.insert(page.end(), bar.begin(), bar.end());
}

// "Negotiations" of that career.
DrawList negotiations(Library& lib, uint32_t frame, SceneReport& report) {
  const pes::screens::TilesView view(lib, pes::screens::TilesView::negotiations, {{1900713, 17891584, "icon_myTeam"}, {1704548, 17891585, "icon_otherTeam"}, {1901117, 18219685, "icon_scout"},
                                           {3342419, 18219684, "icon_search"}, {42008743, 18219687, "icon_favoritePlayer"}, {1638887, 18219723, "icon_youthTeam"}}, 0, 0);
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  add(view.draw(frame, &report));
  add_budgets(made, lib, report);
  add(footer(lib, {{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}}, &report));
  return made;
}

// "Management Career" in the captured career of LIVERPOOL R on 29 August 2022 (manager_tiles, manager_titles, manager_titles_end, manager_season,
// manager_season_before), and in the other captured career the titles before the first one (manager_titles_none) and a favourite player's page
// (manager_favourite), with the question whether to forget the player (manager_question).
// The club's pages. club_numbers: the players' numbers; _picked: with the first one to be exchanged; _moved: and the focus on the fourth.
DrawList club_page(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using namespace pes::screens;
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  std::vector<pes::ui::ButtonHint> hints{{kReturnButton, "Return"}};
  if (which.starts_with("club_numbers")) {
    std::map<uint16_t, ShirtNumbersView::Holder> all{{1, {0, "ALISSON"}}, {2, {2, "N. TAGLIAFICO"}}, {3, {4, "FABINHO"}}, {4, {1, "V. VAN DIJK"}}, {5, {5, "G. WIJNALDUM"}},
        {6, {4, "LUCAS LEIVA"}}, {7, {5, "LUIS ALBERTO"}}, {9, {12, "ROBERTO FIRMINO"}}, {10, {9, "S. MANÉ"}}, {11, {10, "M. SALAH"}}, {12, {1, "J. GOMEZ"}}, {14, {5, "J. HENDERSON"}},
        {16, {0, "A. MERET"}}, {17, {8, "W. HARRINGTON"}}, {18, {8, "T. MINAMINO"}}, {19, {10, "Á. DI MARÍA"}}, {20, {0, "M. NEUER"}}, {21, {2, "L. SPINAZZOLA"}}, {22, {12, "J. DEFOE"}},
        {23, {10, "X. SHAQIRI"}}, {26, {2, "A. ROBERTSON"}}, {27, {12, "D. ORIGI"}}, {29, {12, "A. BARNES"}}, {30, {8, "J. BEARNE"}}, {32, {1, "J. MATIP"}}, {48, {9, "C. JONES"}}};
    ShirtNumbersView view(lib, all, 0);
    if (which != "club_numbers") view.pick(1, 0);
    if (which == "club_numbers_moved") view.move({pes::ui::Direction::down, true}, 0);
    add(team_header(lib, 173, "LIVERPOOL R").draw(kAtRest, &report));
    add(view.draw(frame, &report));
    if (view.picked()) hints = {{kReturnButton, "Cancel"}};
    if (view.can_confirm()) hints.insert(hints.begin(), {kConfirmButton, "Confirm"});
    hints.push_back({pes::ui::kXButton, "Player Info"});
  } else if (which.starts_with("club_role")) {   // club_roles: the first row; club_role: Leader; _does: its second page; _bad: "Bad Boy", second page
    std::vector<TeamRolesView::Row> rows{{"Team Role", 0}, {"Youth Prospect", 1}, {"Protégé", 1}, {"Leader", 2}, {"Star Player", 2}, {"Team Player", 2}, {"Creator", 2}, {"Rising Star", 3}, {"Bad Boy", 3}};
    while (rows.size() < 23) rows.push_back({"", 3});
    TeamRolesView view(lib, rows, 0);
    TeamRolesView::Content c;
    const auto words = [&](uint32_t n) { return std::string(lib.text(n).value_or("")); };
    if (which == "club_roles") {
      c.title = "Team Role", c.explained = {words(14745688), words(17039426)};
    } else {
      const bool bad = which == "club_role_bad";
      for (int i = 0; i < (bad ? 8 : 3); ++i) view.move({pes::ui::Direction::down, true}, 0);
      if (which != "club_role") view.turn();
      c.title = bad ? "Bad Boy" : "Leader", c.second_heading = "Details";
      c.personality = {{{"Team Player", "Lone Wolf"}, {"Passion", "Composure", true}, {"Technique", "Strength", false, true}, {"Insight", "Instinct"}}};
      c.effects = {{{"Finances", 0}, {"Condition", 1}, {"Growth", 0}, {"Team Spirit", 0}}};
      c.holders = {{1, "J. GOMEZ (Lv. 3)"}, {0, "A. MERET (Lv. 1)"}, {2, "N. TAGLIAFICO (Lv. 3)"}, {1, "J. MATIP (Lv. 2)"}};
      const auto effects = pes::ml::view::role_effects(bad ? 21 : 6);
      for (const auto& e : effects.basic) {
        std::string line = words(e.text);
        if (const size_t at = line.find("%s"); at != std::string::npos) line.replace(at, 2, words(e.strength));
        c.basic.push_back(line);
      }
      if (c.basic.empty()) c.basic = {words(393259)};
      for (const auto& e : effects.special) c.special.push_back(words(e.text));
      if (c.special.empty()) c.special = {words(393259)};
    }
    view.content(c);
    add(header(lib).draw(kAtRest, &report));
    add(view.draw(frame, &report));
  } else if (which == "club_performance") {
    ClubPerformanceView view(lib, 0);
    add(header(lib).draw(kAtRest, &report));
    add(view.draw(frame, &report));
    hints.insert(hints.begin(), {kConfirmButton, "Confirm"});
  } else if (which.starts_with("club_results")) {
    const bool cup = which == "club_results_cup";
    std::vector<PlayerResultsView::Row> rows;
    const auto row = [&](int position, const char* name, int games, int goals, int assists, const char* rating) {
      rows.push_back({position, name, {std::to_string(games), std::to_string(goals), std::to_string(assists), rating, "0", "0"}});
    };
    const char* const none = "---";
    row(0, "ALISSON", 1, 0, 0, "6.2"), row(1, "J. GOMEZ", 1, 0, 0, "6.0"), row(1, "V. VAN DIJK", 1, 0, 0, "6.1"), row(3, "T. ALEXANDER-ARNOLD", 1, 0, 0, "6.2");
    row(2, "A. ROBERTSON", 1, 0, 0, "5.8"), row(4, "FABINHO", 1, 0, 0, "6.0"), row(5, "J. HENDERSON", 0, 0, 0, none), row(5, "LUIS ALBERTO", 1, 0, 0, "5.5");
    row(10, "M. SALAH", 1, 0, 0, "6.1"), row(9, "S. MANÉ", 1, 1, 0, "6.3"), row(12, "ROBERTO FIRMINO", 1, 0, 1, "6.0"), row(0, "M. NEUER", 0, 0, 0, none);
    row(1, "J. MATIP", 0, 0, 0, none), row(2, "N. TAGLIAFICO", 0, 0, 0, none), row(5, "G. WIJNALDUM", 1, 0, 0, "5.5"), row(10, "X. SHAQIRI", 0, 0, 0, none);
    if (!cup) {
      const auto season = [&](size_t at, int games, int goals, int assists, const char* rating) { rows[at].values = {std::to_string(games), std::to_string(goals), std::to_string(assists), rating, "0", "0"}; };
      season(0, 6, 0, 0, "6.2"), season(1, 6, 0, 0, "5.9"), season(2, 6, 0, 0, "6.1"), season(3, 6, 0, 2, "6.2"), season(4, 6, 0, 0, "5.7"), season(5, 6, 0, 1, "5.9");
      season(6, 4, 0, 1, "5.4"), season(7, 6, 0, 3, "5.5"), season(8, 6, 2, 0, "6.2"), season(9, 6, 3, 0, "6.1"), season(10, 6, 4, 1, "5.8"), season(14, 2, 0, 0, "5.5");
    }
    while (rows.size() < 28) row(0, "", 0, 0, 0, none);
    std::vector<PlayerResultsView::Page> pages(7, {cup ? "2022-2023  European Super Cup" : "Overall Records", rows});
    PlayerResultsView view(lib, pages, true);
    if (cup) view.turn(1), view.turn(1);
    add(team_header(lib, 173, "LIVERPOOL R").draw(kAtRest, &report));
    add(view.draw(frame, &report));
    hints.insert(hints.begin(), {pes::ui::kHelpButton, "Help"});
  } else if (which.starts_with("club_status")) {
    using View = PlayerStatusView;
    using enum View::Arrow;
    std::vector<View::Row> rows;
    const auto row = [&](uint32_t id, const char* name, int position, int rating, const char* words, View::Arrow arrow = none) { rows.push_back({player_picture(lib, id), name, position, rating, words, arrow}); };
    View::Kind kind = View::Kind::absent;
    if (which == "club_status") {
      kind = View::Kind::called_up;
      row(0, "ALISSON", 0, 91, "BRAZIL National Team"), row(0, "J. GOMEZ", 1, 86, "ENGLAND National Team"), row(0, "V. VAN DIJK", 1, 90, "NETHERLANDS National Team");
      row(0, "T. ALEXANDER-ARNOLD", 3, 91, "ENGLAND National Team"), row(0, "A. ROBERTSON", 2, 85, "SCOTLAND National Team"), row(0, "FABINHO", 4, 86, "BRAZIL National Team");
      row(0, "J. HENDERSON", 5, 83, "ENGLAND National Team"), row(0, "G. WIJNALDUM", 5, 83, "NETHERLANDS National Team"), row(0, "M. SALAH", 10, 89, "EGYPT National Team");
      for (int i = 0; i < 11; ++i) row(0, "S. MANÉ", 9, 89, "SENEGAL National Team");
    } else if (which == "club_status_moves") {
      kind = View::Kind::movements;
      row(0, "W. HARRINGTON", 8, 72, "Joined", in), row(0, "A. MERET", 0, 86, "Joined", in), row(0, "Á. DI MARÍA", 10, 85, "Joined", in), row(0, "M. NEUER", 0, 88, "Joined", in);
      row(0, "J. DEFOE", 12, 73, "Joined", in), row(0, "L. SPINAZZOLA", 2, 79, "Joined", in), row(0, "LUCAS LEIVA", 4, 76, "Joined", in), row(0, "A. BARNES", 12, 70, "Joined", in);
      row(0, "LUIS ALBERTO", 5, 84, "Joined", in), row(0, "N. TAGLIAFICO", 2, 82, "Joined", in);
    }
    add(header(lib).draw(kAtRest, &report));
    add(View(lib, kind, rows).draw(frame, &report));
    hints.insert(hints.begin(), {pes::ui::kHelpButton, "Help"});
  }
  add(footer(lib, hints, &report));
  return made;
}

DrawList manager(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using namespace pes::screens;
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  std::vector<pes::ui::ButtonHint> hints{{kReturnButton, "Return"}};
  if (which == "manager_favourite" || which == "manager_question") {   // the original also shows the player himself
    FavouritePlayerView view(lib);
    view.player({"M. KANA", 55, {{"Sep 9 2020", "Registered to Favorite Players"}}}, 0, 1);
    made = view.draw(frame, &report);
    hints = {{kHelpButton, "Help"}, {kReturnButton, "Return"}, {pes::ui::kXButton, "Delete"}};
    if (which == "manager_question") {
      const std::string text = pes::platform::fill_places(text_of(lib, 17694874), {"M. KANA"});
      add(DialogView(lib, {"", text, {{text_of(lib, 0x6C0007)}, {text_of(lib, 0x6C0006)}}}, 0).draw(frame, &report));
      hints = {{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
    }
  } else if (which == "manager_offers" || which == "manager_offers_none") {
    OfferKindsView::Kind clubs{{}, text_of(lib, 1901201) + "\n" + text_of(lib, 17891521)};
    if (which == "manager_offers") clubs.teams = {{173, "MANCHESTER B", text_of(lib, 1901202)}};
    add(OfferKindsView(lib, {clubs, {}}, 0, 0).draw(frame, &report));
    hints = {{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
  } else if (which.starts_with("manager_offer")) {   // the offer of a club: manager_offer, with the focus on it manager_offer_club, taken manager_offer_taken; its menus _accept, _decline; the messages after them _accepted, _declined, still over the old state
    const auto is = [&](const char* w) { return which == std::string("manager_offer_") + w; };
    OffersView view(lib, true, {{173, "MANCHESTER B", text_of(lib, 1638907), "English League", text_of(lib, is("taken") || is("decline") || is("declined") ? 1901207 : 1901202)}}, 0);
    if (which != "manager_offer") view.move({pes::ui::Direction::down, true}, 0);
    add(view.draw(frame, &report));
    if (is("accept") || is("decline"))
      add(DialogView(lib, {"MANCHESTER B", "", {{text_of(lib, is("accept") ? 73728097 : 1704485)}, {text_of(lib, 1048613)}, {text_of(lib, 3932234)}}}, 0).draw(frame, &report));
    hints = {{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
    if (is("accepted") || is("declined")) {
      const std::string until = pes::platform::fill_places(text_of(lib, 17957808), {text_of(lib, 1638817), "30"});
      const std::string text = is("accepted") ? pes::platform::fill_places(text_of(lib, 17957722), {"MANCHESTER B"}) : text_of(lib, 41353748);
      add(DialogView(lib, {"", text + "\n" + until, {{text_of(lib, 0x6C0019)}}}, 0).draw(frame, &report));
      hints = {{kConfirmButton, "Confirm"}};
    }
  } else if (which == "manager_titles_none") {
    add(TitlesView(lib, {}, 0).draw(frame, &report));
  } else if (which == "manager_tiles") {
    add(TilesView(lib, TilesView::management, {{4915263, 17694872, "icon_titleCollection"}, {4915277, 17694871, "icon_favoritePlayers"}, {4915264, 17694873, "icon_result"}, {1901190, 18219688, "icon_offer"}}, 0, 0)
            .draw(frame, &report));
    hints = {{kHelpButton, "Help"}, {kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
  } else if (which.starts_with("manager_titles")) {
    const std::vector<std::string> twice{"2020 - 2021", "2021 - 2022"}, thrice{"2020 - 2021", "2021 - 2022", "2022 - 2023"};
    TitlesView view(lib, {{{"Club International Cup", 1}, "2", twice, ""}, {{"European Club Championship", 2}, "2", twice, ""}, {{"European Super Cup", 4}, "2", twice, ""},
                          {{"English League", 9}, "2", twice, ""}, {{"English Cup", 15}, "2", twice, ""}, {{"English Super Cup", 73}, "3", thrice, ""}}, 0);
    if (which == "manager_titles_end") for (int i = 0; i < 5; ++i) view.move({pes::ui::Direction::down, true}, 0);
    add(view.draw(frame, &report));
  } else if (which.starts_with("manager_season")) {
    SeasonView view(lib);
    SeasonView::Season season;
    if (which == "manager_season")
      season = {"2022 - 2023", "LIVERPOOL R", "Seasons: 3 ", 101, {{{"English Super Cup", 73}, "Consecutive Wins: 3"}},
                   {{"ALISSON", 0, ""}, {"J. GOMEZ", 1, ""}, {"V. VAN DIJK", 1, ""}, {"\"The Conductor\" T. ALEXANDER-ARNOLD", 3, ""}, {"A. ROBERTSON", 2, ""}, {"FABINHO", 4, ""}, {"J. HENDERSON", 5, ""},
                    {"LUIS ALBERTO", 5, "Joined"}, {"\"The Golden Foot\" M. SALAH", 10, ""}, {"\"Lightning Striker\" S. MAN\u00c9", 9, ""}}};
    else
      season = {"2021 - 2022", "LIVERPOOL R", "Seasons: 2 ", 101, {{{"English League", 9}, "Consecutive Wins: 2"}, {{"English Cup", 15}, "Consecutive Wins: 2"}, {{"English Super Cup", 73}, "Consecutive Wins: 2"}},
                   {{"ALISSON", 0, "League's Best Eleven"}, {"J. GOMEZ", 1, ""}, {"V. VAN DIJK", 1, "Player of the Season of English League."}, {"\"The Conductor\" T. ALEXANDER-ARNOLD", 3, "Assist Leader of English League."},
                    {"A. ROBERTSON", 2, ""}, {"FABINHO", 4, ""}, {"J. HENDERSON", 5, ""}, {"\"The King\" G. WIJNALDUM", 5, ""}, {"\"The Golden Foot\" M. SALAH", 10, ""},
                    {"\"Lightning Striker\" S. MAN\u00c9", 9, "Top Scorer of English League."}}};
    season.players.resize(which == "manager_season" ? 33 : 43);   // as many as the captured lists have
    view.season(season, which == "manager_season" ? 2 : 1, 3);
    add(view.draw(frame, &report));
  }
  add(footer(lib, hints, &report));
  return made;
}

// The conditions of an offer: for a player of another club (offer_transfer), or a contract to his own (offer_renewal).
DrawList offer(Library& lib, bool renewal, uint32_t frame, SceneReport& report) {
  using K = pes::screens::OfferLine::Kind;
  const auto bar = [](const char* name, int at, int last = 11) { return pes::screens::OfferLine{K::bar, name, "", at, last}; };
  pes::screens::OfferContent c;
  const std::vector<pes::screens::OfferLine> player{{K::heading, "Player"}, bar("Annual salary", 5), {K::choice, "Contract Length", renewal ? "5 years" : "2 years"}, bar("Release Fee", 0, 12),
                                               bar("Appearance Bonus", 0), bar("Win Bonus", 0), bar("Clean Sheet Option", 0)};
  if (!renewal) c.lines = {{K::heading, "Team"}, bar("Transfer Fee", 5), bar("Sell On Option", 0), {K::box, "Players to be traded"}};
  c.lines.insert(c.lines.end(), player.begin(), player.end());
  if (!renewal) c.panels.push_back({"Negotiations with FORTALEZA", "Transfer Fee", "\xC2\xA5 70,000,000", {{"Sell On Option", "Off"}, {"Players to be traded", "Off"}}, "His club is open to the idea of selling the player to us."});
  c.panels.push_back({renewal ? "Negotiations with O. VRANJE\xC5\xA0" : "Negotiations with J. QUINTERO", "Annual salary", renewal ? "\xC2\xA5 68,150,000" : "\xC2\xA5 96,237,500",
                      {{"Contract ends", renewal ? "8/31/2025" : "8/31/2022"}, {"Release Fee", "Off"}, {"Appearance Bonus", "Off"}, {"Win Bonus", "Off"}, {"Clean Sheet Option", "Off"}},
                      renewal ? "He's satisfied with our club, so negotiations should go smoothly." : "The player has a good impression of our club. That should give us some leeway in the negotiations."});
  pes::screens::OfferView v(lib, 0);
  v.content(std::move(c), 0);
  DrawList out = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { out.insert(out.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  add_budgets(out, lib, report);
  add(v.draw(frame, &report));
  add(footer(lib, {{kReturnButton, "Return"}}, &report));
  return out;
}

// "My Team" of that career without any bid, under a window of the player's menu: his transfer policy (open, or refused with two boxes ticked) or his role's effect
// (there the window hides the market value: a stand-in as wide as the original's).
DrawList negotiation_window(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using pes::screens::NegotiationRow;
  using Offer = pes::screens::NegotiationOffer;
  const bool role = which == "negotiation_role", refused = which == "negotiation_refused";
  const auto text = [&](uint32_t n) { return text_of(lib, n); };
  std::vector<NegotiationRow> rows;
  for (const auto& [name, position, rating] : {std::tuple{"VAN CROMBRUGGE", 0, "78"}, {"M. KANA", 1, "71"}, {"V. KOMPANY", 1, "79"}, {"M. MURILLO", 3, "73"}, {"E. COBBAUT", 2, "74"},
           {"P. \xC5\xBDULJ", 5, "73"}, {"A. LOKONGA", 4, "74"}, {"J. DOKU", 10, "72"}, {"F. AMUZU", 6, "74"}, {"M. VLAP", 8, "78"}, {"D. JOVELJI\xC4\x86", 12, "71"}, {"D. ROEF", 0, "72"},
           {"K. SARDELLA", 3, "70"}, {"E. KAYEMBE", 4, "69"}, {"S. DEWAELE", 4, "72"}, {"S. NASRI", 8, "75"}, {"Y. VERSCHAEREN", 8, "76"}}) rows.push_back({name, position, rating});
  rows.resize(36);
  pes::screens::NegotiationView view(lib, 0);
  view.rows(std::move(rows), role ? 9 : 0, 0);
  view.page(Offer{.kind = Offer::Kind::selling, .with = "", .picture = "", .status = "-", .fee = {"-", ""}, .value = "\xC2\xA5 687,500,000",
                  .details = {{text(1901312), "-"}, {text(1901159), "-"}},
                  .held = {{text(1901294), role ? "\xC2\xA5 770,000,000" : "None"}, {text(1704607), role ? "8/31/2024" : "8/31/2023"}, {text(1901312), "Off"}},
                  .comment = role ? "His contract ends on 8/31/2024." : "His contract ends on 8/31/2023."}, text(1901155), 1, 6);
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(pes::screens::team_header(lib, 174, "ANDERLECHT").draw(kAtRest, &report));
  add(view.draw(frame, &report, true));
  add_budgets(made, lib, report);
  std::vector<pes::screens::ListDialog::Row> menu{{text(1900723), true}, {text(1901250)}, {text(1901251), true}, {text(36044815)}, {text(1901252)}, {text(1900600)}};
  if (role) menu.insert(menu.begin() + 4, {text(1704550)});
  pes::screens::ListDialogView below(lib, {role ? "M. VLAP" : "VAN CROMBRUGGE", std::move(menu)}, 0);
  for (int k = 0; k < 2; ++k) below.move({pes::ui::Direction::down, true}, 0);
  add(below.draw(frame, &report, true));
  if (role) {
    const pes::screens::RoleView v(lib, {"Star Player", {{text(1835229), {"\xE3\x83\xBB" "Added Fan-Favorite Bonus. (S)"}}}});
    add(v.draw(frame, &report));
    add(footer(lib, {{kReturnButton, "Return"}}, &report));
  } else {
    const pes::screens::PolicyView v(lib, {refused, {refused, refused, false}}, 0);
    add(v.draw(frame, &report));
    add(footer(lib, v.hints(), &report));
  }
  return made;
}

// Its letter on the last day of the transfer window, with eleven hours left.
DrawList deadline_letter(Library& lib, uint32_t frame, SceneReport& report) {
  std::string text = text_of(lib, 17039420);
  text.replace(text.find("%d"), 2, "11");
  pes::screens::DeadlineLetterView v(lib, text, 174);
  v.clock(11, 4);
  DrawList made = moving_background(lib).draw(0, &report);
  for (const DrawList& d : {v.draw(frame, &report), footer(lib, {{kConfirmButton, "Confirm"}}, &report)}) made.insert(made.end(), d.begin(), d.end());
  return made;
}

// The letter after that career has let a player go.
DrawList staff_report(Library& lib, uint32_t frame, SceneReport& report) {
  const pes::screens::StaffReportView v(lib, {text_of(lib, 3342558), "You have let VAN CROMBRUGGE go.\n" + text_of(lib, 17891609),
                                              {text_of(lib, 1639046), "\xC2\xA5 2,668,900,000", "(\xC2\xA5 -73,600,000)"}, {text_of(lib, 1639047), "\xC2\xA5 319,675,000", "(\xC2\xA5 +184,075,000)"}, 174});
  DrawList made = moving_background(lib).draw(0, &report);
  for (const DrawList& d : {v.draw(frame, &report), footer(lib, {{kConfirmButton, "Confirm"}}, &report)}) made.insert(made.end(), d.begin(), d.end());
  return made;
}

// "My Team" of that career with a bid for the last player of the squad, and "Other Teams" with the club's own bid for one.
DrawList negotiation_offer(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  const bool buying = which == "negotiation_bid", menu = which == "negotiation_menu";
  using pes::screens::NegotiationRow;
  using Offer = pes::screens::NegotiationOffer;
  constexpr uint32_t kOurs = 174, kBidder = 5354, kSeller = 2404;
  std::vector<NegotiationRow> rows;
  if (buying) rows = {{"I. NAGUIB", 1, "74", NegotiationRow::Mark::in}};
  else {
    rows.resize(19);
    for (const auto& [name, position, rating] : {std::tuple{"L. DIMATA", 12, "77"}, {"F. BOECKX", 0, "70"}, {"R. VERCAUTEREN", 0, "61"}, {"L. LISSENS", 1, "64"}, {"A. NAJAR", 3, "71"},
             {"K. LAWRENCE", 2, "70"}, {"T. LUTONDA", 2, "63"}, {"A. TREBEL", 5, "75"}, {"P. GERKENS", 8, "72"}, {"K. ROOFE", 12, "73"}, {"A. COLASSIN", 12, "67"}, {"A. SAELEMAEKERS", 7, "75"},
             {"T. DIDILLON", 0, "76"}, {"S. KUMS", 4, "77"}, {"K. MUSONA", 9, "72"}, {"B. SANNEH", 1, "73"}, {"O. VRANJE\xC5\xA0", 1, "71"}}) rows.push_back({name, position, rating});
    rows.back().mark = NegotiationRow::Mark::out;
  }
  pes::screens::NegotiationView view(lib, 0);
  const size_t last = rows.size() - 1;
  view.rows(std::move(rows), last, 0);
  const auto text = [&](uint32_t n) { return text_of(lib, n); };
  const Offer sale{.kind = Offer::Kind::selling, .with = "R\xC4\xB0ZESPOR", .picture = pes::screens::team_emblem(lib, kBidder, 80), .status = "Waiting for response: Full Transfer",
                   .fee = {"\xC2\xA5 52,000,000", ""}, .value = "\xC2\xA5 100,000,000", .details = {{text(1901312), "Off"}, {text(1901159), "-"}},
                   .held = {{text(1901294), "None"}, {text(1704607), "1/31/2023"}, {text(1901312), "Off"}},
                   .comment = "A transfer offer has been received.\nI think we've got some leeway for renegotiation."};
  const Offer bid{.kind = Offer::Kind::buying, .with = "QATOREJAN", .picture = pes::screens::team_emblem(lib, kSeller, 40), .status = "Currently Negotiating: Full Transfer",
                  .fee = {"\xC2\xA5 1,226,250,000", ""}, .salary = {"\xC2\xA5 90,012,500", ""}, .value = "\xC2\xA5 1,751,800,000", .held_salary = "\xC2\xA5 84,825,000",
                  .salary_name = "Proposed Annual salary", .held_salary_name = "Current Annual salary",
                  .details = {{text(1901294), "\xC2\xA5 2,084,637,500"}, {text(1704607), "8/31/2021"}, {text(1901152), "Off"}, {text(1901310), "Off"}, {text(1901197), "Off"},
                              {text(1901312), "Off"}, {text(1901159), "-"}},
                  .held = {{text(1901294), "\xC2\xA5 2,347,400,000"}, {text(1704607), "1/31/2022"}},
                  .comment = "We are currently in negotiations.\nIt will take several days before we have an answer. Keep your fingers crossed."};
  view.page(buying ? bid : sale, text(1901155), 1, buying ? 5 : 6);
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(pes::screens::team_header(lib, kOurs, "ANDERLECHT").draw(kAtRest, &report));
  add(view.draw(frame, &report, menu));
  add_budgets(made, lib, report);
  if (menu) {
    const pes::screens::ListDialogView d(lib, {"O. VRANJE\xC5\xA0", {{text(1900723), true}, {text(1901250)}, {text(1638655), true}, {text(1901110)}, {text(1900653)}, {text(1900581)},
                                                                    {text(1901251), true}, {text(36044815)}, {text(1901252)}, {text(1900600)}}}, 0);
    add(d.draw(frame, &report));
    add(footer(lib, d.hints(), &report));
    return made;
  }
  std::vector<ButtonHint> hints{{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}, {pes::ui::kXButton, text(2621542)}};
  if (!buying) hints.insert(hints.begin(), {pes::ui::kHelpButton, "Help"});
  add(footer(lib, hints, &report));
  return made;
}

// The choice of the player an offer gives in exchange, with the focus on the row for nobody.
DrawList exchange_list(Library& lib, uint32_t frame, SceneReport& report) {
  using List = pes::screens::PlayerListView;
  List view(lib, std::vector<std::string>(7, text_of(lib, 1638909)), List::Layout::plain, 0);
  std::vector<List::Row> rows(36);
  rows[0].nobody = true;
  size_t at = 1;
  for (const auto& [name, position, rating] : {std::tuple{"T. DIDILLON", 0, "76"}, {"M. KANA", 1, "71"}, {"V. KOMPANY", 1, "79"}, {"M. MURILLO", 3, "73"}, {"E. COBBAUT", 2, "74"}, {"P. \xC5\xBDULJ", 5, "73"},
           {"A. LOKONGA", 4, "74"}, {"J. DOKU", 10, "72"}, {"F. AMUZU", 6, "74"}, {"M. VLAP", 8, "78"}, {"D. JOVELJI\xC4\x86", 12, "71"}, {"D. ROEF", 0, "72"}, {"K. SARDELLA", 3, "70"},
           {"E. KAYEMBE", 4, "69"}, {"S. DEWAELE", 4, "72"}, {"S. NASRI", 8, "75"}})
    rows[at++] = {name, position, {{List::Value::Kind::rating, rating}}};
  view.rows(std::move(rows), 0);
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(pes::screens::team_header(lib, 174, "ANDERLECHT").draw(kAtRest, &report));
  add_budgets(made, lib, report, "\xC2\xA5 2,668,900,000", "\xC2\xA5 319,675,000");
  add(view.draw(frame, &report));
  add(footer(lib, {{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}, {pes::ui::kXButton, text_of(lib, 2621542)}}, &report));
  return made;
}

// The course of a player's rating with the captured curves: beside the list of players, and on the page of the negotiations (development_talks).
DrawList development(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  const bool talks = which == "development_talks";
  pes::screens::Development d;
  d.within = 1 / 6.0f;
  const auto curve = [](std::initializer_list<int> ratings) { std::vector<float> v; for (const int r : ratings) v.push_back(float(r) / 100.0f); return v; };
  if (talks) {
    d.ages = {29, 31, 33};
    d.now = 71;
    d.actual = curve({74, 74, 74, 74, 72, 71, 71});
    d.expected = curve({0, 0, 0, 0, 0, 71, 70, 70, 70});
    d.training = curve({0, 0, 0, 0, 0, 71, 71, 70, 70});
    d.training_words = text_of(lib, 3342463);
    pes::screens::NegotiationView view(lib, 0);
    view.page(pes::screens::NegotiationRole{{"-", {}, 0, 0}, d}, text_of(lib, 1704102), 6, 6);
    return view.draw(frame, &report);
  }
  d.ages = {20, 23, 26};
  d.now = 77;
  d.actual = curve({72, 74, 74, 76, 76, 77, 77, 77, 77});
  d.expected = curve({0, 0, 0, 0, 0, 0, 0, 77, 79, 79, 79, 79, 79});
  d.training = curve({0, 0, 0, 0, 0, 0, 0, 77, 79, 79, 80, 80, 80});
  d.training_words = text_of(lib, 3342463) + " (4\uFF05)";
  return pes::screens::player_panel(lib, d, text_of(lib, 1638566), 8, 9, {789, 119}).draw(frame, &report);
}

// "Scouting" of that career: the list of orders with the focus on the first or the second, the first with its menu, and the page of the first and the second order.
DrawList scouting(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using List = pes::screens::ScoutListView;
  using Page = pes::screens::ScoutOrderView;
  using pes::screens::ScoutedPosition;
  using pes::screens::TeamPart;
  const auto text = [&](uint32_t n) { return text_of(lib, n); };
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  const bool second = which == "scout_second", menu = which == "scout_menu";
  if (which == "scout_orders" || second || menu) {
    List view(lib, 0);
    view.orders({List::Order{.active = true, .position = text(3342450), .area = text(2031709), .focus = text(2031710), .budget = text(3342465),
                             .found = {{"I. NAGUIB", 1, "74"}, {"J. QUINTERO", 1, "74"}, {"J. CAMPO", 7, "72"}}},
                 List::Order{.active = true, .position = 8, .area = "FRANCE", .focus = text(2424925), .budget = text(3342466), .message = text(18219718)}, List::Order{}}, 0);
    if (second) view.move({pes::ui::Direction::down, true}, 0);
    add(view.draw(frame, &report, menu));
    add_budgets(made, lib, report, "\xC2\xA5 2,668,900,000", "\xC2\xA5 319,675,000");
    if (menu) add(pes::screens::DialogView(lib, {" ", "", {{text(1901168)}, {text(1901117)}}}, 0).draw(frame, &report));
    add(footer(lib, {{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}}, &report));
    return made;
  }
  const bool france = which == "scout_order_france";
  const auto texts = [&](std::initializer_list<uint32_t> list) { std::vector<ScoutedPosition> v; for (const uint32_t n : list) v.push_back(text(n)); return v; };
  Page::Content c;
  c[Page::on] = {texts({1900777, 1900735}), 1};
  c[Page::position] = {{text(3342450), text(1901118), TeamPart::attack, TeamPart::midfield, TeamPart::defence, TeamPart::goal}, france ? 3u : 0u};
  c[Page::special] = {{text(1901118), 8}, france ? 1u : 0u, france};
  c[Page::area] = {{text(1901118), "FRANCE"}, france ? 1u : 0u};
  c[Page::focus] = {texts({1901118, 2424925}), france ? 1u : 0u};
  c[Page::budget] = {texts({3342465, 3342466}), france ? 1u : 0u};
  Page view(lib, c, france ? Page::Map{"scoutSetting-area-france", {12, 68}} : Page::Map{"scoutSetting-area-all", {}}, 0);
  if (france) view.move({pes::ui::Direction::up, true}, 0);
  add(view.draw(frame, &report));
  add_budgets(made, lib, report, "\xC2\xA5 2,668,900,000", "\xC2\xA5 319,675,000");
  add(footer(lib, {{kReturnButton, "Return"}}, &report));
  return made;
}

// The abilities and the skills in the order of the game's pages.
constexpr uint32_t kAbilityNames[] = {2359409, 2359412, 2293939, 2359447, 2359443, 2359442, 2359413, 2359334, 2359404, 2359340, 2359390, 2359402, 2359403, 2359336, 2359446, 2359445, 2359302, 2359410, 2359416, 2359448, 2359411, 1835157, 1835158, 1835159, 1835160, 2359364, 2359366, 2359368, 2359419};
constexpr uint32_t kSkillNames[] = {23068750, 23068775, 23068716, 23068751, 23068752, 23068776, 23068766, 23068767, 23068777, 23068769, 23068733, 23068778, 23068786, 23068738, 23068779, 23068780, 23068754, 23068770, 23068755, 23068756, 23068787, 23068757, 23068758, 23068759, 23068771, 23068781, 23068772, 23068760, 23068782, 2424859, 23068747, 23068783, 23068784, 23068773, 2424867, 23068735, 23068785, 23068774, 23068761, 23068720, 23068768};

// The pages behind the training lists: a player's training with the way he is trained now (training_kinds) and the points of the focused one
// (training_focus), and "Skill Training" with a player in it, with its question (skill_question), or on a skill nobody can learn (skill_nobody).
DrawList training(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  const auto text = [&](uint32_t n) { return text_of(lib, n); };
  add(which == "training_focus" ? header(lib).draw(kAtRest, &report) : pes::screens::team_header(lib, 174, "ANDERLECHT").draw(kAtRest, &report));   // of a youth: the list of the youth team
  std::vector<ButtonHint> hints{{pes::ui::kHelpButton, "Help"}, {kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
  if (which.rfind("training_", 0) == 0) {
    using View = pes::screens::TrainingView;
    const bool focus = which == "training_focus";
    struct Given { int value, good, arrows; double bar; };   // the width of the bar in the capture
    static constexpr std::array<Given, 29> kField{{{60, 0, 0, 69.42}, {70, 0, 2, 24.38}, {69, 0, 1, 56.38}, {73, 0, 0, 40.62}, {75, 1, 2, 66.07}, {73, 0, 3, 23.57}, {57, 0, 0, 61.72}, {86, 2, 1, 40.34}, {62, 0, 0, 49.22},
        {65, 0, 1, 23.59}, {68, 0, 1, 28.95}, {67, 0, 1, 38.56}, {85, 2, 0, 33.15}, {78, 1, 2, 61.39}, {89, 2, 2, 48.97}, {63, 0, 1, 48.35}, {69, 0, 1, 58.47}, {85, 2, 2, 26.92}, {83, 1, 2, 30.74},
        {81, 1, 0, 49.88}, {40, 0, 0, 0}, {40, 0, 0, 0}, {40, 0, 0, 0}, {40, 0, 0, 0}, {40, 0, 0, 0}, {2, 1, -1, 0}, {2, 1, 0, 37.35}, {6, 2, 3, 31.72}, {1, 0, 2, 64.49}}};
    static constexpr std::array<Given, 29> kKeeper{{{40, 0, 1, 40.89}, {42, 0, 1, 33.65}, {54, 0, 1, 30.27}, {40, 0, 1, 26.26}, {52, 0, 0, 28.12}, {66, 0, 0, 42.83}, {48, 0, 2, 29.46}, {70, 0, 0, 35.29}, {55, 0, 2, 62.58},
        {62, 0, 0, 55.39}, {54, 0, 0, 60.26}, {59, 0, 0, 37.12}, {68, 0, 2, 49.23}, {71, 0, 0, 25.74}, {70, 0, 0, 45.02}, {61, 0, 0, 65.08}, {60, 0, 0, 34.69}, {42, 0, 0, 23.82}, {45, 0, 0, 27.03},
        {41, 0, 0, 38.04}, {58, 0, 0, 38.67}, {71, 0, 0, 63.39}, {71, 0, 0, 60.3}, {71, 0, 0, 24.63}, {58, 0, 0, 24.7}, {3, 2, -1, 0}, {3, 2, 2, 65.74}, {5, 2, 1, 35.93}, {2, 1, 0, 30.5}}};
    std::vector<View::Ability> abilities;
    for (size_t i = 0; i < 29; ++i) {
      const Given& g = (focus ? kKeeper : kField)[i];
      View::Ability& a = abilities.emplace_back(View::Ability{text(kAbilityNames[i]), std::to_string(g.value), g.good, {}, {}});
      if (g.arrows >= 0) a.arrows = g.arrows, a.progress = g.bar ? (g.bar - 18) / 52 : 0;
    }
    std::vector<View::Kind> kinds;
    for (int k = 0; k <= 22; ++k) kinds.push_back({text(pes::ml::training_kind_text(k)), k == 0 || k == 22 || (!focus && k >= 11 && k <= 15)});
    View view(lib, focus ? "N. HANNAWALD" : "V. KOMPANY", kinds, focus ? 0 : 14, 0);
    view.abilities(abilities);
    if (focus) {
      std::array<std::string, View::kAreas> names;
      for (size_t i = 0; i < names.size(); ++i) names[i] = text(pes::ml::training_area_text(int(i)));
      view.areas(kinds.back().name, names, {2, 0, 1}, 5, 0);
      for (int i = 0; i < 2; ++i) view.move({Direction::down, true}, 0);
      add(information_bar(lib, "", {{text(42008608), "2"}}).draw(kAtRest, &report));
      hints.erase(hints.begin() + 1);
    }
    add(view.draw(frame, &report));
    add(footer(lib, hints, &report));
    return made;
  }
  using View = pes::screens::SkillTrainingView;
  const bool nobody = which == "skill_nobody", question = which == "skill_question";
  std::vector<View::Row> rows;
  for (const uint32_t n : kSkillNames) rows.push_back({text(n), false});
  if (!nobody) rows[0].ticked = true;
  View view(lib, rows, nobody ? 30 : 0, 0);
  view.details(nobody ? View::Details{rows[30].name, "Improves the distance of throws by the goalkeeper.", text(17694876) + "\n" + text(17694877), "45 Days", {"GK Awareness 80 or higher", "Acceleration 80 or higher"}, {}, ""}
                      : View::Details{rows[0].name, "Enables players to execute the Scissors Feint at high speed.", pes::ui::pad_text(text(17170849)), "30 Days (30 day(s) remaining)",
                                      {"Dribbling 80 or higher", "Ball Control 75 or higher"}, {{8, "Y. VERSCHAEREN (In Training)"}, {9, "Z. BAKKALI"}}, ""});
  add(view.draw(frame, &report, question));
  if (question) {
    hints.erase(hints.begin());
    add(pes::screens::DialogView(lib, {"", text(17694880), {{text(0x6C0007)}, {text(0x6C0006)}}}, 0).draw(frame, &report));
  }
  add(footer(lib, hints, &report));
  return made;
}

// The pages about the club's money in that career: the account, one of its explanations, two breakdowns, the settings.
DrawList money(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using pes::screens::SettingsView;
  using Kind = SettingsView::Row::Kind;
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  const auto text = [&](uint32_t n) { return text_of(lib, n); };
  add(header(lib).draw(kAtRest, &report));
  std::vector<ButtonHint> hints{{kReturnButton, "Return"}};
  if (which == "money_report") {
    const std::string yen = "\xC2\xA5 ";
    add(pes::screens::BudgetReportView(lib, "At the end of each month, we have a chance to earn a bonus, depending on our merchandise sales and gate receipts.\nAugust 2020's Earnings",
                                       {{{text(1639046), yen + "2,669,825,000", "(" + yen + "+925,000)", text(1901346), {{text(5046283), yen + "+925,000"}}},
                                         {text(1639047), yen + "362,300,000", "(" + yen + "+42,625,000)", "Annual salary Budget Balance",
                                          {{text(1901329), yen + "+31,825,000"}, {text(1901330), yen + "+10,800,000"}}}}})
            .draw(frame, &report));
  } else if (which == "money_settings") {
    std::vector<SettingsView::Row> rows;
    for (const uint32_t n : {1901329, 1901330, 1901331, 3342530, 1901334, 5046283, 1901333})
      rows.push_back({text(n), rows.size() == 6 ? "Pay with Salary Budget" : rows.size() < 4 ? "Receive as Salary Budget" : "Receive as Transfer Budget", Kind::choice});
    add(SettingsView(lib, {text(1901328), text(1901337), "", 6}, rows, 0).draw(frame, &report));
  } else if (which == "money_account" || which == "money_sponsors") {
    const bool asked = which == "money_sponsors";
    std::vector<SettingsView::Row> rows;
    const char* kAmounts[] = {"+1,962,475,000", "+2,870,750,000", "+1,022,450,000", "+105,962,500", "+0", "+0", "+0", "-3,003,787,500"};
    for (const uint32_t n : {1901262, 1900831, 1900832, 1901265, 1900838, 1901263, 1900798}) rows.push_back({text(n), ""});
    rows.push_back({"Annual salary", ""});
    for (size_t i = 0; i < rows.size(); ++i) rows[i].value = std::string("\xC2\xA5 ") + kAmounts[i];
    SettingsView view(lib, {text(1639050), text(17694886), "", 3}, rows, 0);
    if (asked) view.move({Direction::down, true}, 0);
    add(view.draw(frame, &report, asked));
    if (asked) {
      add(pes::screens::DialogView(lib, {"", text(17694888), {{text(7077913)}}}, 0).draw(frame, &report));
      hints = {{kConfirmButton, "Confirm"}};
    } else {
      hints.insert(hints.begin(), {kConfirmButton, "Confirm"});
    }
  } else {
    const bool gate = which == "money_gate", salary = which == "money_salary";
    pes::screens::BreakdownView::Content c{text(gate ? 1900838 : 1901265), text(gate ? 17694891 : 17694890), gate ? "\xC2\xA5 +0" : "\xC2\xA5 +105,962,500", {}};
    if (salary) {
      c = {"Annual salary", "Here you can see the Annual salary of all your players. You do not pay a Annual salary to players who are at the club on loan.", "\xC2\xA5 -3,003,787,500", {}};
      for (const auto& [name, amount] : std::initializer_list<std::pair<const char*, const char*>>{{"V. KOMPANY", "-276,950,000"}, {"S. KUMS", "-170,787,500"}, {"M. VLAP", "-168,262,500"},
             {"L. DIMATA", "-158,162,500"}, {"A. SAELEMAEKERS", "-142,575,000"}, {"Y. VERSCHAEREN", "-141,662,500"}, {"A. TREBEL", "-127,175,000"}, {"S. NASRI", "-122,837,500"}})
        c.rows.push_back({name, std::string("\xC2\xA5 ") + amount});
    } else if (!gate) {
      for (const auto& [name, amount] : std::initializer_list<std::pair<const char*, const char*>>{{"A. TREBEL", "+4,600,000"}, {"S. KUMS", "+4,600,000"}, {"V. KOMPANY", "+4,587,500"},
             {"A. SAELEMAEKERS", "+4,000,000"}, {"M. VLAP", "+4,000,000"}, {"S. NASRI", "+3,800,000"}, {"Y. VERSCHAEREN", "+3,800,000"}, {"K. ROOFE", "+3,600,000"}})
        c.rows.push_back({name, std::string("\xC2\xA5 ") + amount});
    }
    if (!gate) c.rows.resize(33);   // as many players as the squad had
    add(pes::screens::BreakdownView(lib, c, 0).draw(frame, &report));
  }
  add(footer(lib, hints, &report));
  return made;
}

// "Advanced Search" of that career: the page with nothing asked for.
DrawList searching(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using pes::screens::SettingsView;
  using Kind = SettingsView::Row::Kind;
  const int row = which == "search_page" ? 0 : which == "search_nation" ? 2 : 14;
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  const bool wheel = which == "search_leagues" || which == "request_leagues" || which == "request_question" || which == "search_clubs" || which == "search_countries";   // without the header
  if (!wheel) add(header(lib).draw(kAtRest, &report));
  const auto bar = [&](const char* found) {
    add(information_bar(lib, "", {{text_of(lib, 1639086), found}, {text_of(lib, 1639046), "\xC2\xA5 2,668,900,000"}, {text_of(lib, 1639087), "\xC2\xA5 319,675,000"}}).draw(kAtRest, &report));
  };
  if (which == "search_abilities" || which == "search_foot" || which == "search_skills" || which == "search_inspire" || which == "search_roles" || which == "search_positions") {
    using List = pes::screens::ConditionListView;
    std::vector<List::Row> list;
    const std::string_view what = std::string_view(which).substr(7);
    const auto entries = [&](std::span<const uint32_t> names, uint32_t help) { for (const uint32_t n : names) list.push_back({.name = text_of(lib, n), .value = "-", .help = text_of(lib, help)}); };
    List::Kind kind = List::Kind::ticks_with_method;
    uint32_t title = 0;
    std::optional<size_t> at = 0;
    if (what == "abilities" || what == "foot") {
      kind = List::Kind::values, title = 2162696;
      entries(kAbilityNames, 15335487);
      list.push_back({.name = text_of(lib, 2293790), .value = what == "foot" ? text_of(lib, 2293793) : "-", .choice = true, .help = text_of(lib, 15269940)});
      list[28].choice = true;
      if (what == "foot") at = 29;
    } else if (what == "skills") {
      title = 23068763;
      entries(kSkillNames, 23134299);
    } else if (what == "inspire") {
      title = 23068788;
      entries(std::array<uint32_t, 6>{3211309, 3211309, 2359443, 2359443, 2359442, 2359442}, 23134342);
      for (size_t i = 0; i < list.size(); ++i) list[i].name += i % 2 ? "\xE2\x98\x85\xE2\x98\x85" : "\xE2\x98\x85";
      list[2].ticked = true, list[3].open = false, at = 2;
      list[2].help = text_of(lib, 23134345);
    } else if (what == "roles") {
      kind = List::Kind::ticks, title = 1835188;
      entries(std::array<uint32_t, 22>{1835189, 1835190, 1835193, 1835191, 1835205, 1835195, 1835214, 1835215, 1835216, 1835194, 1835206, 1835207, 1835208, 1835196, 1835209, 1835210, 1835211, 1835192, 1835212, 1835213, 1835197, 1835198}, 18154066);
    } else {
      kind = List::Kind::positions, title = 6619184, at.reset();
      static constexpr std::array<std::pair<uint32_t, int>, 13> kPositions{{{6619168, 12}, {6619185, 11}, {6619198, 9}, {6619199, 10}, {6619164, 8}, {6619200, 6}, {6619201, 7},
                                                                                 {6619156, 5}, {6619154, 4}, {6619202, 2}, {6619203, 3}, {6619142, 1}, {6619136, 0}}};
      for (const auto& [name, position] : kPositions) list.push_back({.name = text_of(lib, name), .position = position});
      list[0].ticked = list[1].ticked = true;
    }
    List view(lib, kind, text_of(lib, title), list, kind == List::Kind::positions ? "Or" : "And", at, 0);
    add(view.draw(frame, &report));
    bar(what == "foot" ? "16537" : "17233");
    std::vector<ButtonHint> hints{{kReturnButton, "Return"}};
    if (what == "foot") hints.push_back({pes::ui::kXButton, text_of(lib, 3342402)});
    else if (at) hints.insert(hints.begin(), {kConfirmButton, "Confirm"});
    add(footer(lib, hints, &report));
    return made;
  }
  if (wheel) {
    using Wheel = pes::screens::TeamWheelView;
    using Kind = Wheel::Card::Kind;
    const bool request = which.starts_with("request_"), leagues = request || which == "search_leagues", clubs = which == "search_clubs";
    std::vector<Wheel::Card> cards;
    std::vector<Wheel::Player> best;
    if (leagues) cards = {{Kind::competition, 111, "Jupiler Pro League", 197}, {Kind::competition, 128, "3F Superliga", 203}, {Kind::competition, 9, "English League", 204}, {Kind::competition, 66, "English 2nd Division", 204}, {Kind::competition, 12, "Ligue 1 Uber Eats", 208}, {Kind::competition, 68, "Ligue 2 BKT", 208}};
    else if (clubs) cards = {{Kind::team, 1818, "AAB", {}, Wheel::Strength{{65, 68, 66}, 2}}, {Kind::team, 2067, "AGF"}, {Kind::team, 1832, "BR\xC3\x98NDBY"}, {Kind::team, 2066, "HORSENS"}, {Kind::team, 1207, "K\xC3\x98" "BENHAVN"}};
    else cards = {{Kind::country, 191, "ALBANIA"}, {Kind::country, 192, "ANDORRA"}, {Kind::country, 193, "ARMENIA"}, {Kind::country, 194, "AUSTRIA"}, {Kind::country, 195, "AZERBAIJAN"}};
    if (clubs) best = {{0, "J. RINNE"}, {1, "J. OKORE"}, {1, "M. ROSS"}, {1, "R. THELANDER"}, {3, "P. KRISTENSEN"}, {2, "J. AHLMANN"}, {5, "I. FOSSUM"}, {4, "P. OLSEN"}, {7, "K. KUSK"}, {8, "L. ANDERSEN"}, {12, "T. VAN WEERT"}, {0, "A. FIRTH"}, {1, "K. PEDERSEN"}, {1, "A. B\xC3\x86""RTELSEN"}, {2, "L. KLITTEN"}, {4, "R. KAKEETO"}, {5, "J. PEDERSEN"}, {12, "S. TENGSTEDT"}, {0, "A. HANSEN"}, {3, "K. PALLESEN"}, {5, "M. CHRISTENSEN"}, {5, "M. H\xC3\x96""JHOLT"}, {5, "O. ABILDGAARD"}, {7, "F. B\xC3\x98""RSTING"}, {9, "O. KLITTEN"}, {12, "A. KOUZINE"}};
    if (!clubs && !leagues) best = {{0, "T. STRAKOSHA"}, {1, "B. DJIMSITI"}, {3, "E. HYSAJ"}, {0, "E. BERISHA"}, {1, "M. KUMBULLA"}, {4, "T. XHAKA"}, {1, "K. DERMAKU"}, {5, "L. MEMUSHAJ"}, {10, "O. ROSHI"}, {5, "L. SELAHI"}, {3, "I. BALLIU"}, {5, "Q. LA\xC3\x87""I"}, {12, "B. BALAJ"}, {3, "F. VESELI"}, {4, "A. ABRASHI"}, {5, "E. NDOJ"}, {4, "M. BASHA"}, {4, "K. GJASULA"}, {12, "R. MANAJ"}, {12, "A. SADIKU"}, {5, "K. BARE"}, {6, "E. LENJANI"}, {4, "L. SADIKU"}, {1, "A. ISMAJLI"}, {0, "E. KASTRATI"}, {12, "S. GURI"}, {0, "A. HOXHA"}, {2, "L. TRASHI"}, {9, "M. UZUNI"}, {4, "Y. RAMADANI"}, {5, "A. MU\xC3\x87""OLLI"}, {1, "E. MIHAJ"}};
    Wheel view(lib, text_of(lib, clubs || leagues ? 2162714 : 2293760), leagues ? "" : clubs ? "3F Superliga" : "Europe", cards, leagues && !request ? 1 : 0, 0);
    view.players(best);
    add(view.draw(frame, &report));
    std::vector<ButtonHint> hints{{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
    if (which == "request_question") {
      add(pes::screens::DialogView(lib, {"", text_of(lib, 18219648), {{text_of(lib, 0x6C0019)}}}, 0).draw(frame, &report));
      hints.pop_back();
    }
    add(footer(lib, hints, &report));
    return made;
  }
  std::vector<SettingsView::Row> rows;
  for (const uint32_t n : {2752515, 7078058, 2293760, 6619184, 1900880, 2293765, 1900784, 3342504, 2424925, 2162696, 23068764, 23068788, 23068763, 1835188, 1704549}) rows.push_back({text_of(lib, n), "-"});
  rows.front().kind = Kind::typed;
  rows[10].kind = rows.back().kind = Kind::choice;
  if (row == 2) rows[2].value = "ALBANIA", rows[9].value = text_of(lib, 3342388), rows[14].value = text_of(lib, 1900790);
  rows[4].value = "100 - 250", rows[5].value = "15 - 50", rows[6].value = rows[7].value = "0 - 99,999,900,000", rows[8].value = "40 - 109";
  using pes::screens::RangeDialogView;
  const bool age = which == "search_age", value = which == "search_value", digits = which == "search_digits", preset = which == "search_preset", name = preset || which == "search_name";
  if (age || value) for (int i = age ? 6 : 6; i < 10; ++i) rows[size_t(i)].value = age && i < 9 ? rows[size_t(i)].value : "-";
  if (preset) rows[5].value = rows[8].value = "-";
  if (age) rows[5].value = "15 - 50";
  SettingsView view(lib, {text_of(lib, 3342419), "", text_of(lib, 1900712), 0}, rows, 0);
  for (int i = 0; i < (age ? 5 : value || digits ? 6 : name ? 0 : row); ++i) view.move({pes::ui::Direction::down, true}, 0);
  add(view.draw(frame, &report, age || value || digits || name));
  if (age || value || digits || name) {
    bar("17233");
    std::vector<ButtonHint> hints{{kReturnButton, "Return"}};
    if (!age && !name) hints.insert(hints.begin(), {kConfirmButton, "Confirm"});
    if (age) add(RangeDialogView(lib, RangeDialogView::Kind::bars, text_of(lib, 2293765), {{{"25", 10, 35}, {"50", 35, 35}}}, 0).draw(frame, &report));
    if (value || digits) add(RangeDialogView(lib, RangeDialogView::Kind::amounts, text_of(lib, 1900784), {{{"\xC2\xA5 0"}, {"\xC2\xA5 99,999,900,000"}}}, 0).draw(frame, &report, digits));
    if (digits) add(pes::screens::AmountDialogView(lib, text_of(lib, 1900784), "\xC2\xA5", 0, 0).draw(frame, &report));
    if (preset) {
      const auto numbered = [&](uint32_t text, int i) { std::string t = text_of(lib, text); return t.replace(t.find("%s"), 2, "Preset " + std::to_string(i)); };
      pes::screens::ListDialog d{text_of(lib, 2293922), {{text_of(lib, 7143428), true}}};
      for (int i = 1; i <= 3; ++i) d.rows.push_back({numbered(1901319, i)});
      d.rows.push_back({text_of(lib, 7143429), true});
      for (int i = 1; i <= 3; ++i) d.rows.push_back({numbered(1901320, i)});
      pes::screens::ListDialogView menu(lib, d, 0);
      for (int i = 0; i < 3; ++i) menu.move({pes::ui::Direction::down, true}, 0);
      add(menu.draw(frame, &report, true));
      add(pes::screens::TextDialogView(lib, numbered(1901321, 1), "Preset 1", 0).draw(frame, &report));
    } else if (name) add(pes::screens::TextDialogView(lib, text_of(lib, 2162773), "", 0).draw(frame, &report));
    else add(footer(lib, hints, &report));
    return made;
  }
  bar(row == 2 ? "5" : "17233");
  std::vector<ButtonHint> hints{{kReturnButton, "Return"}, {pes::ui::kYButton, text_of(lib, 2293922)}};
  if (row == 2) hints.insert(hints.begin() + 1, {pes::ui::kXButton, text_of(lib, 3342402)});
  if (row < 14) hints.insert(hints.begin(), {kConfirmButton, "Confirm"});
  add(footer(lib, hints, &report));
  return made;
}

// The clubs of the English leagues that changed places on 30 June 2021 of a captured career.
DrawList promotion(Library& lib, uint32_t frame, SceneReport& report) {
  const pes::screens::PromotionView view(lib, {{{9, {{104, "LEEDS W"}, {377, "BRIGHTON WB"}, {4194, "SHEFFIELD RB"}}}, {66, {{4071, "BOURNEMOUTH RB"}, {388, "NORWICH YG"}, {379, "CARDIFF B"}}}}}, 0);
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  add(view.draw(frame, &report));
  if (view.over(frame)) add(footer(lib, {{kConfirmButton, "Confirm"}}, &report));
  return made;
}

// The mailbox of the captured career on its first day: five of the six mails, all of them new, and the text of the first.
DrawList mail_page(Library& lib, uint32_t frame, SceneReport& report) {
  std::vector<pes::screens::MailRow> rows{{"Training Regimes", "Assistant Coach"}, {"Scouting Activities", "Scout"}, {"Managing the Budget", "Executive Officer"},
                                          {"Your Managerial Career", "Agent"}, {"The main schedule for August", "Associate"}, {"", ""}};
  for (auto& r : rows) r.date = "8/1/2020", r.unread = true;
  pes::screens::MailView view(lib, rows, 0);
  view.body({.text = text_of(lib, 0xE2038C)});
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  add(view.draw(kSubGlow + frame, &report));
  add(footer(lib, {{pes::ui::kReturnButton, text_of(lib, 0x6C0029)}}, &report));
  return made;
}

// The competitions of the captured career on its first day: the categories with the clubs' international ones, those with their teams, and the question
// over either that one or Belgium's league.
DrawList competitions_page(Library& lib, const std::string& what, uint32_t frame, SceneReport& report) {
  using pes::screens::CompetitionListView;
  const std::vector<pes::screens::CompetitionName> clubs{{"Club International Cup", 1}, {"European Club Championship", 2}, {"European Masters Cup", 3}, {"European Super Cup", 4},
      {"South American Championship", 5}, {"AFC Champions League", 8}, {"International Champions Cup NA", 100}, {"International Champions Cup SA", 101}, {"International Champions Cup Asia", 102}};
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  add(header(lib).draw(kAtRest, &report));
  const std::vector<ButtonHint> hints{{kConfirmButton, "Confirm"}, {kReturnButton, "Return"}};
  if (what == "categories") {
    std::vector<pes::screens::CategoryListView::Row> rows{{"Int'l Competitions (Club)", 1}, {"BELGIUM", 8}, {"DENMARK", 12}, {"ENGLAND", 2}, {"FRANCE", 3}, {"ITALY", 5}, {"NETHERLANDS", 7}, {"PORTUGAL", 6}};
    rows.resize(22);
    pes::screens::CategoryListView view(lib, rows, 0);
    view.competitions(clubs);
    add(view.draw(kSubGlow + frame, &report));
    add(footer(lib, hints, &report));
    return made;
  }
  const bool league = what == "competitions_league";
  CompetitionListView view(lib, league ? std::vector<pes::screens::CompetitionName>{{"Jupiler Pro League", 111}, {"Regular season", 111}, {"Playoffs Group A", 111}, {"Playoffs Group B", 111},
                                             {"Belgian Cup", 112}, {"", 113}, {"", 111}} : clubs, 0);
  std::vector<CompetitionListView::Team> teams{{"LIVERPOOL R", 103}};
  if (league) { teams.clear(); for (const auto& [id, name] : kLeagueClubs) teams.push_back({name, id}); }
  view.teams(teams);
  add(view.draw(kSubGlow + frame, &report, what != "competitions"));
  add(footer(lib, hints, &report));
  if (what == "competitions") return made;
  const auto entry = [&](uint32_t text, bool available = false) { return pes::screens::Question::Answer{text_of(lib, text), available}; };
  pes::screens::Question q;
  q.title = league ? "Jupiler Pro League" : "Club International Cup";
  q.answers = {entry(league ? 0x1A0005 : 0x1A022F, league), entry(0x1A00D6), entry(0x1A00D7), entry(0x1A00E9), entry(league ? 0x2810061 : 0x2810062), entry(0x2BC01F5, true)};
  q.focus = league ? 0 : 5;
  add(pes::screens::DialogView(lib, q, 0).draw(kSubGlow + frame, &report));
  return made;
}

void write_draws(std::ofstream& f, const DrawList& list, size_t layer);

DrawList walk(const char* data, const std::string& saves, const std::string& keys, uint32_t frame, pes::screens::MainMenuView::Background background) {
  const char *mods = std::getenv("PES_MODS"), *language = std::getenv("PES_LANGUAGE");
  pes::platform::MenuApp app({data, saves, language ? language : "use", background, 1, mods ? mods : "", {}, std::getenv("PES_TITLE") != nullptr});
  constexpr uint32_t kKey = 90;   // pictures from key to key: the longest movement of the pages is over by then
  uint32_t now = kKey;
  std::stringstream all(keys);
  bool held = false;   // "hold" presses the confirm button and keeps it down, "let" lets it go
  for (std::string k; std::getline(all, k, ','); now += kKey) {
    if (k[0] == '=') {   // "=file" or "=file@frame"
      const size_t at = k.rfind('@');
      std::ofstream out(k.substr(1, at == k.npos ? at : at - 1));
      write_draws(out, app.draw(now - kKey + (at == k.npos ? frame : uint32_t(std::stoul(k.substr(at + 1))))), 0);
      now -= kKey;
      continue;
    }
    if (k.starts_with("pass:")) {   // "pass:count": so many pictures without a key
      const uint32_t count = uint32_t(std::stoul(k.substr(5)));
      for (uint32_t n = 0; n < count; ++n) if (!app.act({}, now - kKey + n)) throw std::runtime_error("the program has ended in between");
      now += count - kKey;
      continue;
    }
    if (k.starts_with("film:")) {   // "film:prefix:count": so many pictures without a key, the draws of each in prefix_<n>
      const size_t at = k.rfind(':');
      for (uint32_t n = 0; n < uint32_t(std::stoul(k.substr(at + 1))); ++n) {
        const uint32_t shown = now - kKey + n;
        if (!app.act({}, shown)) throw std::runtime_error("the program has ended in the film");
        std::ofstream out(k.substr(5, at - 5) + "_" + std::to_string(n));
        write_draws(out, app.draw(shown), 0);
      }
      now += uint32_t(std::stoul(k.substr(at + 1))) - kKey;
      continue;
    }
    pes::platform::MenuInput in;
    if (k == "take") in.confirm = true;
    else if (k == "hold") in.confirm = held = true;
    else if (k == "let") held = false;
    else if (k == "rs") in.stick_pressed = true;
    else if (k == "flick") in.flick = 1;
    else if (k == "turnback") in.turn = -1;
    else if (k == "back") in.back = true;
    else if (k == "y") in.y = true;
    else if (k == "turn") in.turn = 1;
    else if (k == "trigger") in.trigger = 1;
    else if (k == "x") in.x = true;
    else if (k == "erase") in.erase = true;
    else if (k == "help") in.help = true;
    else if (k == "menu") in.menu = true;
    else if (k.starts_with("type:")) in.typed = k.substr(5);
    else if (k != "wait") in.step = Step{k == "up" ? Direction::up : k == "down" ? Direction::down : k == "left" ? Direction::left : k == "right" ? Direction::right : throw std::runtime_error("no such key: " + k), true};
    in.held = held;
    if (in.step) in.down[size_t(in.step->direction)] = true;
    if (!app.act(in, now)) throw std::runtime_error("the program has ended at: " + k);
  }
  std::printf("%s\n", app.title().c_str());
  return app.draw(now - kKey + frame);
}

void write_png(const std::string& path, const Canvas& c) {
  const auto px = c.rgba8();
  std::vector<uint8_t> raw;
  for (int y = 0; y < c.height; ++y) {
    raw.push_back(0);
    raw.insert(raw.end(), px.begin() + long(y) * c.width * 4, px.begin() + long(y + 1) * c.width * 4);
  }
  uLongf n = compressBound(uLong(raw.size()));
  std::vector<uint8_t> z(n);
  compress2(z.data(), &n, raw.data(), uLong(raw.size()), 6);
  std::ofstream f(path, std::ios::binary);
  const auto be = [](uint32_t v) { return std::string{char(v >> 24), char(v >> 16), char(v >> 8), char(v)}; };
  const auto chunk = [&](const std::string& type, const std::string& data) {
    const std::string body = type + data;
    f << be(uint32_t(data.size())) << body << be(uint32_t(crc32(0, reinterpret_cast<const Bytef*>(body.data()), uInt(body.size()))));
  };
  f << "\x89PNG\r\n\x1a\n";
  chunk("IHDR", be(uint32_t(c.width)) + be(uint32_t(c.height)) + std::string("\x08\x06\0\0\0", 5));
  chunk("IDAT", std::string(z.begin(), z.begin() + long(n)));
  chunk("IEND", "");
  if (!f) throw std::runtime_error("cannot write " + path);
}

void write_draws(std::ofstream& f, const DrawList& list, size_t layer) {
  static const char* const kMask[] = {"none", "open", "inside", "close"};
  for (const Draw& d : list) {
    if (d.softens) continue;   // the lists of the captures leave out the original's blur too: it is another shader
    f << "{\"layer\": " << layer << ", \"node\": \"" << d.node << "\", \"mask\": \"" << kMask[int(d.mask)] << "\", \"tex\": ";
    if (d.image) f << '[' << d.image->width << ", " << d.image->height << ", \"" << d.image->name << "\"]"; else f << "null";
    const auto four = [&](const char* n, const float* v) { f << ", \"" << n << "\": [" << v[0] << ", " << v[1] << ", " << v[2] << ", " << v[3] << ']'; };
    four("mul", d.mul);
    four("add", d.add);
    f << ", \"v\": [";
    for (size_t i = 0; i < d.vertices.size(); ++i) {
      const Vertex& v = d.vertices[i];
      f << (i ? ", [" : "[") << v.x << ", " << v.y << ", " << v.u << ", " << v.v;
      for (const uint8_t c : v.colour) f << ", " << int(c);
      f << ']';
    }
    f << "]}\n";
  }
}

// The game plan of the first day in the captures of 31 December 2026 (Anderlecht; an eleven the manager has changed).
DrawList game_plan(Library& lib, const std::string& which, uint32_t frame, SceneReport& report) {
  using View = pes::screens::GamePlanView;
  const auto words = [&](uint32_t n) { return text_of(lib, n); };
  DrawList made = moving_background(lib).draw(0, &report);
  const auto add = [&](const DrawList& d) { made.insert(made.end(), d.begin(), d.end()); };
  std::vector<pes::ui::ButtonHint> hints{{pes::ui::kHelpButton, "Help"}, {kConfirmButton, words(0x6C0023)}, {kReturnButton, words(0x6C0029)},
                                          {pes::ui::kLeftTrigger, words(4063263), pes::ui::kRightTrigger}};
  if (which == "plan_fluid" || which == "plan_presets") hints.push_back({pes::ui::kRightStick, words(4063264)}), hints.push_back({pes::ui::kRightStickPressed, words(3932273)});
  View view(lib, {kAnderlecht, "ANDERLECHT", "GUARDIOLA"}, which == "plan_main" || which == "plan_presets" ? "Game Plan" : which == "plan_tactics" || which == "plan_fluid" ? "Preset Tactics" : which == "plan_attack" ? "Attacking Instructions" : which == "plan_range" ? "Attacking Instructions"
                                                              : which == "plan_defence" ? "Defensive Instructions" : which == "plan_advanced" ? "Advanced Instructions" : which == "plan_formation" ? "Formation Change" : which == "plan_sheet" || which == "plan_taken" || which == "plan_position" ? "Team Sheet/Edit Position" : which == "plan_save" ? "Save" : which == "plan_default" ? "Default" : "Support Settings", 0);
  const std::string face = pes::screens::player_picture(lib, 0);
  View::Pitch pitch{.men = {{{"VAN CROMBRUGGE", face, 0, 78}, {"V. KOMPANY", face, 1, 79}, {"M. KANA", face, 1, 71}, {"M. MURILLO", face, 3, 73}, {"E. COBBAUT", face, 2, 74}, {"A. LOKONGA", face, 4, 74},
                             {"P. ZULJ", face, 4, 71}, {"J. DOKU", face, 7, 71}, {"F. AMUZU", face, 6, 74}, {"M. VLAP", face, 8, 78}, {"D. JOVELJI\xC4\x86", face, 12, 71}}},
                    .places = {{{3, 52}, {11, 40}, {11, 64}, {13, 88}, {13, 16}, {19, 40}, {19, 64}, {31, 88}, {31, 16}, {31, 52}, {43, 52}}}, .formation = "4-2-3-1", .captain = 1};
  using Kind = View::Row::Kind;
  const bool pictured = which == "plan_attack" || which == "plan_range" || which == "plan_defence";
  if (pictured) hints = {hints[0], hints[2]};
  pitch.middle = which == "plan_formation";
  if (which == "plan_condition") view.icons(View::Icons::condition);
  if (which == "plan_fluid") pitch.fluid = View::Pitch::Fluid{words(1114133), 0};
  if (!pictured) view.pitch(pitch);
  if (pictured) hints.pop_back();
  if (which == "plan_tactics" || which == "plan_fluid" || which == "plan_presets" || which == "plan_advanced") view.instructions({"Possession Game", "Short Pass", "Center", "Flexible", "All-out Defense", "Wide", "Aggressive"});
  if (which == "plan_tactics" || which == "plan_fluid") view.rows({{"Formation Change", ""}, {"Attacking Instructions", ""}, {"Defensive Instructions", ""}, {"Advanced Instructions", ""}, {"Fluid Formation", "Off", Kind::choice}}, {}, 0);
  if (which == "plan_advanced")
    view.rows({{"Offense1", "Wing Rotation", Kind::opens, 0, 10, 0}, {"Offense2", "Off", Kind::opens, 0, 10, 1}, {"Defense1", "Wingback", Kind::opens, 0, 10, 2}, {"Defense2", "Off", Kind::opens, 0, 10, 3}}, {}, 0);
  if (which == "plan_formation") view.rows({{"4-5-1 ( 4-2-3-1 ) Default", ""}, {"4-5-1 ( 4-2-3-1 )", ""}, {"4-5-1 ( 4-1-4-1 )", ""}, {"4-5-1 ( 4-3-2-1 )", ""}, {"4-4-2", ""}}, {}, 0);
  const std::vector<View::Row> attack{{"Attacking Style", "Possession Game", Kind::choice}, {"Build Up", "Short Pass", Kind::choice}, {"Attacking Zone", "Center", Kind::choice}, {"Positioning", "Flexible", Kind::choice}, {"Support range", "", Kind::bar, 2}};
  if (which == "plan_attack" || which == "plan_range") view.rows(attack, which == "plan_range" ? pes::ui::ListFocus{4, 1} : pes::ui::ListFocus{}, 0);
  if (which == "plan_attack") view.moving_picture("concept02transitionPosession", "Attacking Style : Possession Game", "Players try to retain possession when there is little space. Any available teammates will then provide the necessary support.", 0);
  if (which == "plan_range") view.moving_picture("sliders01passSupportDistance", "Support range", "The higher the level, the more players tend to spread themselves out when looking to receive passes.", 0);
  if (which == "plan_support") view.rows({{"Go to Simple Settings", ""}, {"Auto-Select Lineup", "Unedited", Kind::choice}, {"Switch Preset Tactics", "Off", Kind::choice}, {"Auto change Attack/Defense Level", "Off", Kind::choice}, {"", ""}, {"", ""}, {"", ""}}, {}, 0);
  const std::vector<View::Man> first_twelve{{"D. ROEF", "", 0, 72}, {"K. SARDELLA", "", 3, 70}, {"E. KAYEMBE", "", 4, 69}, {"S. DEWAELE", "", 4, 72}, {"S. NASRI", "", 8, 75}, {"Y. VERSCHAEREN", "", 8, 76}, {"A. EL HADJ", "", 8, 64},
              {"Z. BAKKALI", "", 9, 74}, {"L. DIMATA", "", 12, 77}, {"F. BOECKX", "", 0, 70}, {"R. VERCAUTEREN", "", 0, 61}, {"L. LISSENS", "", 1, 64}};
  if (which == "plan_main" || which == "plan_support" || which == "plan_condition" || which == "plan_simple") view.bench(first_twelve);
  if (which == "plan_simple") view.simple_tiles(1, words(64881207), 0);
  if (which == "plan_main") view.tiles(1, "Team Sheet/Edit Position", 0);
  if (which == "plan_presets") view.tiles(0, "Preset Tactics 2: Defensive", 0, 1);
  if (which == "plan_sheet" || which == "plan_taken") pitch.places[9][0] = 33, view.pitch(pitch);
  if (which == "plan_sheet") {   // the hand at the goalkeeper, nobody taken
    view.bench(first_twelve);
    view.judged({"30  VAN CROMBRUGGE", face, 0, 78, {}, 0, 1, {0.15, 0.2, 0.75, 0.8, 0.3, 0.2}}, {});
    view.choosing({.hand = View::Hand::pitch, .at = 0, .men = 25}, 0);
  }
  if (which == "plan_taken") {   // J. Doku taken, the hand over the goalkeeper
    const std::array<int, 11> there{40, 57, 60, 66, 62, 67, 62, 71, 72, 70, 64};
    for (size_t i = 0; i < 11; ++i) pitch.men[i].rating = there[i];
    view.pitch(pitch);
    view.bench({{"A. NAJAR", "", 3, 67}, {"K. LAWRENCE", "", 2, 64}, {"T. LUTONDA", "", 2, 57}, {"A. TREBEL", "", 5, 69}, {"P. GERKENS", "", 8, 65}, {"K. ROOFE", "", 12, 70}, {"A. COLASSIN", "", 12, 56},
                {"A. SAELEMAEKERS", "", 7, 75}, {"T. DIDILLON", "", 0, 40}, {"S. KUMS", "", 4, 64}, {"K. MUSONA", "", 9, 67}, {"B. SANNEH", "", 1, 53}});
    using F = View::Frame;
    View::Choosing c{.dark = {{0, 3, 0, 104}, {4, 15, 0, 20}, {4, 15, 21, 83}, {4, 15, 84, 104}, {16, 25, 21, 83}}, .hand = View::Hand::exchange, .at = 0, .men = 25, .first = 12};
    c.pitch = {F::none, F::none, F::none, F::fits, F::none, F::fits, F::none, F::taken, F::fits, F::none, F::none};
    c.bench = {F::fits, F::none, F::none, F::fits, F::fits, F::fits, F::none, F::fits, F::none, F::none, F::none, F::none};
    view.judged({"49  J. DOKU", face, 7, 71, 0, 40, 1, {0.6, 0.65, 0.35, 0.2, 0.85, 0.8}}, View::Judged{"30  VAN CROMBRUGGE", face, 0, 78, 7, 40, 1, {0.15, 0.2, 0.75, 0.8, 0.3, 0.2}});
    view.choosing(c, 0);
  }
  if (which.starts_with("plan_details")) {   // S. Kums, on one of the four pages
    pes::screens::PlanDetails d{.title = "Abilities", .page = size_t(which.back() - '1')};
    d.left.judged = {"5  S. KUMS", face, 4, 77, {}, 0, 1, {0.41, 0.62, 0.36, 0.45, 0.45, 0.53}};
    d.left.facts = {"Team Player", "32", "176", "62", "Orchestrator", pes::screens::PlayerPictures::Foot::right, {}, {0, 1, 0}, false};
    d.left.facts.pitch[6] = d.left.facts.pitch[8] = 1, d.left.facts.pitch[4] = d.left.facts.pitch[5] = 2;
    d.left.skills = {"Step On Ball Control", "One-touch Pass", "Through Passing", "Weighted Pass", "Gamesmanship", "Captaincy"}, d.left.styles = {"Long Ball Expert", "Early Cross"};
    if (d.page == 0) d.title = "Player Info", d.inspires = {"Dribble through", "Low Pass", "Lofted Pass"};
    if (d.page == 1)
      d.names = {"Offensive Awareness", "Ball Control", "Dribbling", "Tight Possession", "Low Pass", "Lofted Pass", "Finishing", "Heading", "Set Piece Taking", "Curl", "Speed", "Acceleration", "Kicking Power", "Jump",
                 "Physical Contact", "Balance", "Stamina"},
      d.left.abilities = {{"65", 0}, {"76", 1}, {"74", 0}, {"75", 1}, {"80", 1}, {"78", 1}, {"64", 0}, {"62", 0}, {"77", 1}, {"75", 1}, {"69", 0}, {"74", 0}, {"78", 1}, {"66", 0}, {"66", 0}, {"77", 1}, {"80", 1}};
    if (d.page == 2)
      d.names = {"Defensive Awareness", "Ball Winning", "Aggression", "GK Awareness", "GK Catching", "GK Clearing", "GK Reflexes", "GK Reach", "NonDom Leg Usage", "NonDom Leg Prec.", "Conditioning", "Injury Resistance"},
      d.left.abilities = {{"73", 0}, {"71", 0}, {"68", 0}, {"40", 0}, {"40", 0}, {"40", 0}, {"40", 0}, {"40", 0}, {"2", 1}, {"3", 2}, {"6", 2}, {"2", 1}};
    if (d.page == 3) d.title = "Skills/Playing Styles";
    add(pes::screens::plan_details(lib, d).draw(frame, &report));
    add(footer(lib, {hints[0], {kReturnButton, words(0x6C0029)}, {pes::ui::kLeftTrigger, "Switch Players", pes::ui::kRightTrigger}}, &report));
    return made;
  }
  if (which == "plan_position") {   // D. Joveljić, who can also stand further back
    view.bench(first_twelve);
    view.judged({"28  D. JOVELJI\xC4\x86", face, 12, 71, {}, 0, 1, {0.5, 0.4, 0.4, 0.3, 0.5, 0.6}}, {});
    view.choosing({.hand = View::Hand::pitch, .at = 10, .hint = words(1048629), .men = 25, .first = 12}, 0);
    add(view.draw(frame, &report));
    add(pes::screens::PositionMenuView(lib, view.upper(), "D. JOVELJI\xC4\x86", {{11, words(6619185), 68}, {12, words(6619168), 71}}, 1, 0).draw(frame, &report));
    hints.erase(hints.begin());
    add(footer(lib, hints, &report));
    return made;
  }
  if (which == "plan_save") view.stored({}, "Create New", true, 0, 0), hints = {hints[1], hints[2]};
  if (which == "plan_default") view.bench(first_twelve), view.question("Reset all topics?", {"Cancel", "Reset"}, 0, 0);
  if (std::getenv("PES_CHOICES")) for (const auto& b : view.choices(12)) std::fprintf(stderr, "{%g, %g}, ", b.x0, b.y0);
  add(view.draw(frame, &report));
  add(footer(lib, hints, &report));
  return made;
}

// The layout as its authors made it: every part by its path, its class, the settings and labels it has.
void write_tree(const Layout& l, const afp::Clip& c, uint16_t id, const std::string& path) {
  if (id == 0 && !c.labels.empty()) {
    std::printf("(root) | %u:", c.frame_count);
    for (const auto& label : c.labels) std::printf(" %s@%u", label.name.c_str(), label.frame);
    std::printf("\n");
  }
  std::set<std::pair<uint16_t, uint16_t>> seen;
  for (const auto& child : c.children) {
    if (child.tag != 0x7f) continue;
    const afp::Command k = afp::parse_command(child.payload);
    const auto clip = l.timeline.clips.find(k.char_id);
    if (const auto shape = l.shapes.find(k.char_id); k.place() && shape != l.shapes.end() && !shape->second.xy.empty()) {
      const std::vector<float>& xy = shape->second.xy;
      float x0 = xy[0], x1 = x0, y0 = xy[1], y1 = y0;
      for (size_t i = 0; i + 1 < xy.size(); i += 2) { x0 = std::min(x0, xy[i]); x1 = std::max(x1, xy[i]); y0 = std::min(y0, xy[i + 1]); y1 = std::max(y1, xy[i + 1]); }
      std::printf("%s/(shape) %g %g %g %g at %g %g scale %g %g\n", path.c_str(), x0, y0, x1, y1, k.x, k.y, k.sx, k.sy);
    }
    if (!k.place() || clip == l.timeline.clips.end() || !seen.insert({k.char_id, k.has(5) ? k.name_off : uint16_t(0)}).second) continue;
    const std::string name = k.has(5) ? l.timeline.name_at(k.name_off) : "", at = (path.empty() ? "" : path + "/") + (name.empty() ? "#" + std::to_string(k.char_id) : name);
    std::printf("%s", at.c_str());
    if (const auto cls = l.script.classes.find(k.char_id); cls != l.script.classes.end()) std::printf(" [%s]", cls->second.c_str());
    if (const afp::Settings* s = l.script.of(id, name))
      for (const auto& [key, v] : *s) {
        if (const auto* n = std::get_if<double>(&v)) std::printf(" %s=%.10g", key.c_str(), *n);
        else if (const auto* t = std::get_if<std::string>(&v)) std::printf(" %s=%s", key.c_str(), t->c_str());
        else if (std::get<bool>(v)) std::printf(" %s", key.c_str());
      }
    if (!clip->second.labels.empty()) std::printf(" | %u:", clip->second.frame_count);
    for (const auto& label : clip->second.labels) std::printf(" %s@%u", label.name.c_str(), label.frame);
    std::printf("\n");
    write_tree(l, clip->second, k.char_id, at);
  }
}

}  // namespace

int main(int argc, char** argv) {
  try {
    const std::vector<std::string> a(argv + 1, argv + argc);
    const char* data = std::getenv("PES_DATA");
    if (a.empty() || !data) { std::fprintf(stderr, "usage: ui_screen <screen> | movie <package> <movie> ...; needs PES_DATA\n"); return 2; }
    pes::vfs::Vfs files;
    files.mount_game(data);
    if (const char* mods = std::getenv("PES_MODS")) std::printf("%s", pes::vfs::report(pes::vfs::mount_mods(files, mods), 5).c_str());
    const char* language = std::getenv("PES_LANGUAGE");
    Library lib([&](const std::string& p) { return files.read(p); }, language ? language : "use");   // the captures' language: American English
    for (const char* p : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"})
      lib.open("common/menu/system/" + std::string(p) + ".bin");

    uint32_t frame = 0;
    std::string png, jsonl, list;
    float scale = 1;   // of the picture; the captured window is 2/3 of 1920 x 1080
    bool boxes = false, tree = false;
    pes::screens::MainMenuView::Background background;
    std::vector<std::pair<std::string, std::string>> texts, plays;
    size_t i = 1 + (a[0] == "movie" || a[0] == "walk" ? 2 : 0);
    const auto next = [&] { if (++i >= a.size()) throw std::runtime_error("missing value"); return a[i]; };
    const auto pair = [&] { const std::string v = next(); const size_t e = v.find('='); if (e == std::string::npos) throw std::runtime_error("path=value expected"); return std::pair(v.substr(0, e), v.substr(e + 1)); };
    for (; i < a.size(); ++i) {
      if (a[i] == "--frame") frame = uint32_t(std::stoul(next()));
      else if (a[i] == "--background") { const std::string b = next(); background = {.footballer = b.at(0) - '0', .colours = b.at(1) - '0'}; }
      else if (a[i] == "--png") png = next();
      else if (a[i] == "--scale") scale = std::stof(next());
      else if (a[i] == "--jsonl") jsonl = next();
      else if (a[i] == "--list") list = next();   // for the renderer trials (src/tools/ui_trial)
      else if (a[i] == "--boxes") boxes = true;
      else if (a[i] == "--tree") tree = true;
      else if (a[i] == "--set") texts.push_back(pair());
      else if (a[i] == "--play") plays.push_back(pair());
      else throw std::runtime_error("unknown option " + a[i]);
    }

    Layers layers;
    SceneReport report;
    std::optional<DrawList> made;   // by a screen of the program itself
    if (a[0] == "movie") { std::stringstream paths(a.at(1));
      for (std::string p; std::getline(paths, p, ',');) lib.open(p);
      if (tree) { const Layout* l = lib.layout(a.at(2)); if (!l) throw std::runtime_error("no layout " + a.at(2)); write_tree(*l, l->timeline.root_clip, 0, ""); }
      layers.push_back({Scene(lib, a.at(2)), frame}); }
    else if (a[0] == "lineup") made = lineup(lib, frame, report);
    else if (a[0] == "main" || a[0] == "ml" || a[0] == "kickoff" || a[0] == "below") made = main_menu(lib, a[0], frame, report);
    else if (a[0].rfind("career", 0) == 0) career_menu(lib, frame, a[0], made.emplace(), report);
    else if (a[0] == "load" || a[0] == "save" || a[0] == "save_again") made = saves(lib, a[0], frame, report);
    else if (a[0] == "results" || a[0] == "fixtures" || a[0] == "table" || a[0] == "table_before") made = round_page(lib, a[0], frame, report);
    else if (a[0] == "group_asia" || a[0] == "group_euro") made = group_page(lib, a[0] == "group_asia", frame, report);
    else if (a[0].rfind("categories", 0) == 0 || a[0].rfind("competitions", 0) == 0) made = competitions_page(lib, a[0], frame, report);
    else if (a[0] == "promotion") made = promotion(lib, frame, report);
    else if (a[0] == "mail") made = mail_page(lib, frame, report);
    else if (a[0] == "offer_transfer" || a[0] == "offer_renewal") made = offer(lib, a[0] == "offer_renewal", frame, report);
    else if (a[0].starts_with("plan_")) made = game_plan(lib, a[0], frame, report);
    else if (a[0].starts_with("club_")) made = club_page(lib, a[0], frame, report);
    else if (a[0].starts_with("manager_")) made = manager(lib, a[0], frame, report);
    else if (a[0] == "negotiations") made = negotiations(lib, frame, report);
    else if (a[0] == "negotiation_policy" || a[0] == "negotiation_refused" || a[0] == "negotiation_role") made = negotiation_window(lib, a[0], frame, report);
    else if (a[0].rfind("development", 0) == 0) made = development(lib, a[0], frame, report);
    else if (a[0] == "exchange_list") made = exchange_list(lib, frame, report);
    else if (a[0].rfind("scout_", 0) == 0) made = scouting(lib, a[0], frame, report);
    else if (a[0].starts_with("search_") || a[0].starts_with("request_")) made = searching(lib, a[0], frame, report);
    else if (a[0].rfind("money_", 0) == 0) made = money(lib, a[0], frame, report);
    else if (a[0].rfind("training_", 0) == 0 || a[0].rfind("skill_", 0) == 0) made = training(lib, a[0], frame, report);
    else if (a[0] == "deadline_letter") made = deadline_letter(lib, frame, report);
    else if (a[0] == "staff_report") made = staff_report(lib, frame, report);
    else if (a[0].rfind("negotiation_", 0) == 0) made = negotiation_offer(lib, a[0], frame, report);
    else if (a[0] == "schedule" || a[0] == "schedule_match") made = schedule_page(lib, a[0] == "schedule_match", frame, report);
    else if (a[0] == "calendar") made = calendar_page(lib, frame, report);
    else if (a[0] == "walk") made = walk(data, a.at(1), a.at(2), frame, background);
    else throw std::runtime_error("unknown screen " + a[0]);
    if (made && !(texts.empty() && plays.empty() && !boxes)) throw std::runtime_error("this screen takes no --set, --play or --boxes");
    for (const auto& [p, t] : texts) layers.back().scene.part(p).text = t;
    for (const auto& [p, l] : plays) layers.back().scene.part(p).label = l;

    DrawList all;
    std::ofstream out;
    if (!jsonl.empty()) out.open(jsonl);
    if (made) { if (out.is_open()) write_draws(out, *made, 0); all = std::move(*made); }
    for (size_t n = 0; n < layers.size(); ++n) {
      DrawList d = layers[n].scene.draw(layers[n].frame, &report);
      if (out.is_open()) write_draws(out, d, n);
      if (boxes) for (const auto& [p, b] : layers[n].scene.boxes(layers[n].frame)) std::printf("%s %.2f %.2f %.2f %.2f\n", p.c_str(), b.x0, b.y0, b.x1, b.y1);
      all.insert(all.end(), std::make_move_iterator(d.begin()), std::make_move_iterator(d.end()));
    }
    std::printf("draws %zu, unresolved %zu, too wide %zu, missing letters %d\n", all.size(), report.unresolved.size(), report.too_wide.size(), report.missing_letters);
    for (const auto& u : report.unresolved) std::printf("  unresolved %s\n", u.c_str());
    for (const auto& u : report.too_wide) std::printf("  too wide %s\n", u.c_str());
    if (!png.empty()) { Canvas c(int(1920 * scale + 0.5f), int(1080 * scale + 0.5f)); for (size_t k = 3; k < c.rgba.size(); k += 4) c.rgba[k] = 1; rasterise(all, c, scale); write_png(png, c); }
    if (!list.empty()) { std::erase_if(all, [](const Draw& d) { return d.softens; }); trial::write_list(list, all); }   // the trials' form has no blur
    return 0;
  } catch (const std::exception& e) { std::fprintf(stderr, "ui_screen: %s\n", e.what()); return 1; }
}
