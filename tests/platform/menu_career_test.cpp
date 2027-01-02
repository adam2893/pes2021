// Weeks of a career played by the buttons of the original's screens, and written down as the commands a person would type. The typed career program then
// reads that file: at every stop its career must be the same, byte for byte (UI-3, acceptance).
//   menu_career_test <saves folder with a career in slot 1> <commands file> <last day, such as 2021-09-20>      needs PES_DATA; 77 without it
#include <cinttypes>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <optional>
#include <set>
#include <stdexcept>
#include <vector>

#include "button_player.h"
#include "career_screens.h"
#include "file_storage.h"
#include "ml/career_view.h"
#include "ml/competition_view.h"
#include "ml/date.h"
#include "ml/general_settings.h"
#include "ml/manager_view.h"
#include "ml/ml_day.h"
#include "ml/money_view.h"
#include "ml/save_slots.h"

namespace {

constexpr size_t kSaving = 240;   // pictures until the two windows of a save have gone

struct Player : ButtonPlayer {
  // The schedule, from the career's page and back to it: nothing is typed for it, so it must not change the career.
  void look_at_schedule() {
    press({Key::right, Key::right, Key::take, Key::take});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the schedule was not opened");
    const auto today = pes::ml::view::day_of(career().world.date);
    for (const auto& x : pes::ml::view::season_schedule(career().world, app.career()->tables.competitions)) {
      if (x.day <= today) continue;
      press({Key::down});
      if (!x.match) continue;
      press({Key::take});   // its round
      if (app.depth() != kCareer + 2) throw std::runtime_error("the round was not opened");
      press({Key::back});
      break;
    }
    press({Key::back, Key::left, Key::left});
    if (app.depth() != kCareer) throw std::runtime_error("the schedule was not left");
    ++looks;
  }
  int looks = 0;

  // Competition Info: the category below the first one, its first competition, the table of that and back to the career's page.
  void look_at_competitions() {
    press({Key::right, Key::right, Key::right, Key::right, Key::take, Key::take});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the competitions were not opened");
    press({Key::down, Key::take, Key::take, Key::take});   // the question's first answer: Rankings
    if (app.depth() != kCareer + 3) throw std::runtime_error("the table was not opened");
    press({Key::back, Key::take, Key::back});   // from the table to the list, a question and out of it
    if (app.depth() != kCareer + 2) throw std::runtime_error("the question was not left");
    press({Key::back, Key::back, Key::left, Key::left, Key::left, Key::left});
    if (app.depth() != kCareer) throw std::runtime_error("the competitions were not left");
    ++competitions;
  }
  int competitions = 0;

  // System > Auto-save, on the second place: to switch it on is to save there. From the first entry of the menu and back to it.
  void switch_auto_save(bool on) {
    press({Key::right, Key::right, Key::right, Key::right, Key::right, Key::take, Key::down, Key::take});
    if (app.depth() != kCareer + 2) throw std::runtime_error("the question about Auto-save was not asked");
    press({Key::right, Key::take});
    if (on) {
      press({Key::take, Key::take, Key::right, Key::take});   // the notice, the place last used, and written over
      wait(kSaving);
      typed << "save 2\n";
    }
    if (app.depth() != kCareer || career().world.auto_save != on) throw std::runtime_error("Auto-save was not switched, depth " + std::to_string(app.depth()));
    press({Key::left, Key::left, Key::left, Key::left, Key::left});
  }
  // After a stop: the second place holds this day when the career saves itself today, and an older one when it does not.
  void check_auto_save() {
    pes::platform::FileStorage files(saves);
    const uint32_t kept = pes::ml::load_slot(files, 2).world.date, today = career().world.date;
    if ((kept == today) != pes::ml::saves_itself(career().world)) throw std::runtime_error("Auto-save: the second place holds another day than it should");
    ++(kept == today ? saved : not_saved);
  }
  std::string saves;
  int saved = 0, not_saved = 0;

  // Team Information: the four pages about another club of the own league and about a national team, to look at only.
  void look_at_teams() {
    const auto at = [&](size_t depth, const char* page) { if (app.depth() != depth) throw std::runtime_error(std::string("not opened or not left: ") + page + ", depth " + std::to_string(app.depth()) + " after " + std::to_string(teams)); };
    press({Key::right, Key::right, Key::right, Key::right, Key::take, Key::down, Key::take});
    at(kCareer + 1, "the teams");
    const size_t clubs = kCareer + 2, question = clubs + 1;
    const auto pages = [&] {
      at(question, "the question about a team");
      press({Key::take});                                       // Game Plan
      const size_t plan = app.depth();
      press({Key::take, Key::down, Key::up, Key::take, Key::sort, Key::list, Key::messages, Key::page, Key::back, Key::back});   // the lineup: nobody is moved
      at(plan, "the lineup");
      press({Key::left, Key::take, Key::take, Key::down, Key::right, Key::right, Key::take, Key::back, Key::down, Key::take, Key::down, Key::left, Key::back, Key::back});   // the instructions: none is changed
      at(plan, "the instructions");
      press({Key::right, Key::right, Key::take, Key::down, Key::take, Key::right, Key::back});   // the takers
      at(plan, "the takers");
      press({Key::back});
      at(clubs, "the game plan of a team");
      press({Key::take, Key::down, Key::take});
      at(question, "the squad of a team");
      press({Key::down, Key::back, Key::take, Key::down, Key::down, Key::take});
      at(question, "the manager of a team");
      press({Key::page, Key::page, Key::back, Key::take, Key::down, Key::down, Key::down, Key::take});
      at(question, "the records of a team");
      press({Key::page, Key::down, Key::back});
      at(clubs, "the pages of a team");
    };
    press({Key::take, Key::down, Key::down, Key::down, Key::take});
    pages();
    press({Key::back});                                         // the groups again
    press(Key::down, 40);
    press({Key::take, Key::down, Key::take});                   // the second national team of the last part of the world
    pages();
    press({Key::back, Key::back, Key::left, Key::left, Key::left, Key::left});
    at(kCareer, "the teams");
    ++teams;
  }
  int teams = 0;

  // Squad List: all its lists and all pages of a player, put in another order, two players compared, and back to the career's page.
  void look_at_squad() {
    press({Key::right, Key::right, Key::take, Key::down, Key::take});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the squad list was not opened");
    for (int n = 0; n < 9; ++n) press({Key::list, Key::page, Key::down});
    press({Key::sort, Key::right, Key::down, Key::right, Key::down, Key::take});   // by rating, the lowest first
    if (app.depth() != kCareer + 1) throw std::runtime_error("the squad was not sorted");
    press({Key::take});
    if (app.depth() != kCareer + 2) throw std::runtime_error("the player's menu was not opened");
    press({Key::down, Key::down, Key::down, Key::take, Key::down});
    for (int n = 0; n < 9; ++n) press({Key::page});
    press({Key::back, Key::left, Key::left});
    if (app.depth() != kCareer) throw std::runtime_error("the squad list was not left");
    check();
    ++squads;
  }
  int squads = 0;

  // "Edit Player Number": the first two numbers change sides.
  void look_at_numbers() {
    const auto& w = career().world;
    const auto holder = [&](uint16_t n) -> std::optional<uint32_t> {
      for (const uint32_t p : w.user_team()->roster) if (w.players[p].shirt == n) return p;
      return std::nullopt;
    };
    const auto one = holder(1), two = holder(2);
    if (!one && !two) throw std::runtime_error("nobody has the number 1 or 2");
    press({Key::right, Key::take, Key::down, Key::down, Key::down, Key::down, Key::down, Key::take});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the numbers were not opened");
    press({Key::sort});
    if (app.depth() != kCareer + 2) throw std::runtime_error("the player was not opened from the numbers");
    press({Key::back});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the player was not left for the numbers");
    press({Key::take, Key::page, Key::page, Key::back, Key::up});                    // picked and given up
    for (int n = 0; n < 8; ++n) press({Key::page});
    press({Key::take, Key::right, Key::take});
    if (holder(1) != two || holder(2) != one) throw std::runtime_error("the numbers were not exchanged");
    typed << "shirt #" << (one ? *one : *two) << (one ? " 2\n" : " 1\n");
    press({Key::back, Key::left});
    if (app.depth() != kCareer) throw std::runtime_error("the numbers were not left");
    check();
    ++numbers;
  }
  int numbers = 0;

  // The other pages about the club, to look at only: the three of "Player Status", then "Club Performance" with its competitions and results.
  void look_at_club() {
    const auto at = [&](size_t depth, const char* page) { if (app.depth() != depth) throw std::runtime_error(std::string("not opened or not left: ") + page); };
    press({Key::right, Key::right, Key::take, Key::down, Key::down, Key::take});
    at(kCareer + 1, "Player Status");
    press({Key::down, Key::page, Key::page, Key::down, Key::up, Key::page, Key::back, Key::take, Key::down, Key::down, Key::down, Key::take});
    at(kCareer + 1, "Team Role List");
    press({Key::page, Key::down, Key::down, Key::down, Key::page, Key::up, Key::up, Key::up, Key::up, Key::page, Key::back, Key::take, Key::down, Key::down, Key::down, Key::down, Key::take});
    at(kCareer + 1, "Club Performance");
    press({Key::take, Key::down});
    at(kCareer + 2, "the club's competitions");
    press({Key::back, Key::down, Key::take, Key::page, Key::down, Key::page});
    at(kCareer + 2, "Player Results");
    press({Key::back, Key::back, Key::left, Key::left});
    at(kCareer, "Club Performance");
    check();
    ++clubs;
  }
  int clubs = 0;

  // The club's money: the account with one explanation and two breakdowns, the report when there is one, and one income sent to the other budget.
  void look_at_money() {
    press({Key::right, Key::right, Key::right, Key::take, Key::down, Key::down, Key::take});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the account was not opened");
    press({Key::take, Key::take, Key::down, Key::down, Key::down, Key::take});
    if (app.depth() != kCareer + 2) throw std::runtime_error("the sales were not opened");
    press({Key::down, Key::back, Key::down, Key::down, Key::down, Key::down, Key::take});
    for (int n = 0; n < 9; ++n) press({Key::down});
    press({Key::back, Key::back});
    const bool report = pes::ml::view::budget_report_available(career().world);
    if (report) { press({Key::take, Key::down, Key::down, Key::down, Key::take, Key::back}); ++reports; }
    const auto before = pes::ml::view::budget_choices(career().world);
    press({Key::take, Key::down, Key::down, Key::down});
    if (report) press({Key::down});
    press({Key::take, Key::down, Key::right, Key::back});
    if (before == pes::ml::view::budget_choices(career().world)) throw std::runtime_error("the budget's choice was not kept");
    typed << "budgets 2\n";
    press({Key::left, Key::left, Key::left});
    if (app.depth() != kCareer) throw std::runtime_error("the money was not left");
    check();
    ++moneys;
  }
  int moneys = 0, reports = 0;

  // "Management Career" with its empty record or its first season, and the list of favourites, where one player more is ticked. The next look finds them on
  // their page and gives the first one up.
  void look_at_manager() {
    using namespace pes::ml;
    press({Key::right, Key::right, Key::right, Key::take, Key::down, Key::take});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the manager's career was not opened");
    if (app.music() != 0) throw std::runtime_error("the manager's career has not the songs of the menus");
    press({Key::take});
    if (app.depth() != kCareer + 2) throw std::runtime_error("the titles were not opened");
    press({Key::back, Key::down, Key::take});
    if (app.depth() != kCareer + 2) throw std::runtime_error("the seasons were not opened");
    press({Key::down, Key::page, Key::back});
    const auto mine = view::favourite_players(career().world);
    press({Key::up, Key::right, Key::take});
    if (mine.empty()) press({Key::take});   // told that there are none
    else {
      if (app.depth() != kCareer + 2) throw std::runtime_error("the favourite's page was not opened");
      press({Key::down, Key::page, Key::sort, Key::right, Key::take});   // give up the one shown: yes
      const uint32_t shown = mine[mine.size() > 1 ? 1 : 0];
      if (view::favourite_players(career().world).size() != mine.size() - 1 || favourite_ticked(career().world, shown)) throw std::runtime_error("the favourite was not given up");
      typed << "favourites #" << shown << " off\n";
      ++given_up;
      if (mine.size() > 1) press({Key::back});
    }
    if (app.depth() != kCareer + 1) throw std::runtime_error("the favourites were not left");
    ask_a_club();
    press({Key::back, Key::take, Key::down, Key::down, Key::down, Key::down});
    if (view::budget_report_available(career().world)) press({Key::down});
    press({Key::take});   // the list
    if (app.depth() != kCareer + 1) throw std::runtime_error("the list of favourites was not opened");
    const auto ticked = [&] {
      std::set<uint32_t> out;
      for (const auto& d : career().world.history.diaries) if (d.ticked) out.insert(d.player);
      return out;
    };
    for (int n = 0; n < 2 * managers; ++n) press({Key::down});   // past those of the first look
    for (int n = 0; n < 2; ++n) {
      const auto before = ticked();
      press({Key::down, Key::take});
      for (const uint32_t x : ticked()) if (!before.count(x)) typed << "favourites #" << x << "\n";
      if (ticked().size() == before.size()) throw std::runtime_error("the player was not ticked");
    }
    press({Key::back, Key::left, Key::left, Key::left});
    if (app.depth() != kCareer) throw std::runtime_error("the manager's pages were not left");
    check();
    ++managers;
  }
  // "Manager Offers": who plays for a club of the first league, then a request to that club; the second time another club, which replaces the first.
  void ask_a_club() {
    using namespace pes::ml;
    const int page = kCareer + 2;
    press({Key::down, Key::take, Key::down, Key::take});   // no nation asks for him: its line opens nothing
    if (app.depth() != page) throw std::runtime_error("the offers were not opened");
    press({Key::up, Key::take, Key::take, Key::take, Key::take});   // the list, his request, the message, the first league
    if (app.depth() != page + 3) throw std::runtime_error("the clubs of a league were not opened");
    for (int n = 0; n < 2 + managers; ++n) press({Key::down});
    press({Key::take, Key::down, Key::down, Key::take});
    if (app.depth() != page + 4) throw std::runtime_error("the club's players were not shown");
    press({Key::down, Key::take, Key::back, Key::take, Key::take, Key::right, Key::take});
    const auto& request = career().world.manager_offers.request;
    if (app.depth() != page + 1 || !request || request->club == asked) throw std::runtime_error("the club was not asked");
    asked = request->club;
    typed << "ask " << view::team_id(asked) << "\n";
    press({Key::down, Key::take, Key::back, Key::back, Key::back});   // its line has a menu, too
    if (app.depth() != kCareer + 1) throw std::runtime_error("the offers were not left");
  }
  int managers = 0, given_up = 0;
  uint32_t asked = 0xFFFFFFFFu;

  // Help: the topics about the career, two of them read, and the explanation of a page.
  void look_at_help() {
    const auto at = [&](size_t depth, const char* what) { if (app.depth() != depth) throw std::runtime_error(std::string("Help: ") + what + ", depth " + std::to_string(app.depth())); };
    press({Key::help, Key::down, Key::take, Key::down, Key::page, Key::back});
    at(kCareer + 1, "the topics");
    press({Key::back, Key::right, Key::right, Key::take, Key::down, Key::down, Key::take, Key::help});
    at(kCareer + 2, "the page Player Status");
    press({Key::back, Key::back, Key::take, Key::down, Key::down, Key::down, Key::down, Key::take, Key::help});
    at(kCareer + 1, "Club Performance has none");
    press({Key::back, Key::left, Key::left});
    at(kCareer, "not left");
    check();
    ++helps;
  }
  int helps = 0;

  // The two newest mails: the mailbox marks them as read, as the command does that shows one.
  void read_mails() {
    const size_t mails = career().world.mailbox.size();
    if (!mails) return;
    const bool by_entry = letters % 2;   // by the button, or by "Messages" under "Manager's Office"
    if (by_entry) press({Key::right, Key::right, Key::right, Key::take, Key::take});
    else press({Key::messages});
    if (app.depth() != kCareer + 1) throw std::runtime_error("the mailbox was not opened");
    typed << "news 1\n";
    if (mails > 1) { press({Key::down}); typed << "news 2\n"; }
    press({Key::back});
    if (app.depth() != kCareer) throw std::runtime_error("the mailbox was not left");
    if (by_entry) press({Key::left, Key::left, Key::left});
    check();
    ++letters;
  }
  int letters = 0;
};

// The schedule's contents for this new career, against the captured pages of the original for the same club (1 and 22 August 2020).
bool as_captured(const pes::platform::CareerSession& s) {
  using namespace pes::ml;
  const World& w = s.career.world;
  const auto season = view::season_schedule(w, s.tables.competitions);
  const auto on = [&](int year, int month, int day) { for (const auto& x : season) if (x.day == view::Day{year, month, day}) return x; return view::ScheduleDayView{}; };
  size_t matches = 0;
  for (const auto& x : season) matches += x.match.has_value();
  // The picture of a match while time goes on: meetings of rivals have their own, both matches against the same club alike.
  const pes::platform::CareerScreens screens(s);
  std::set<uint32_t> rivals, others;
  for (const auto& x : season) {
    if (!x.match) continue;
    const int ground = screens.calendar(w.date, make_date(x.day.year, x.day.month, x.day.day)).last.ground;
    if (ground != 5 && ground != 6) return false;
    (ground == 6 ? rivals : others).insert(x.match->home == w.manager_club ? x.match->away : x.match->home);
  }
  for (const uint32_t r : rivals) if (others.contains(r)) return false;
  std::printf("%zu rivals:", rivals.size());
  for (const uint32_t r : rivals) std::printf(" %s", s.names.team(r).c_str());
  std::puts("");
  if (rivals.empty() || others.empty()) return false;
  const view::StrengthView gent = view::strength_view(w, s.tables.development, view::team_with_id(w, 1196));
  return season.size() == 365 && matches == view::manager_matches(w, false).size() && on(2020, 8, 22).match && on(2020, 8, 29).match && on(2020, 7, 26).event == 47 &&
         on(2020, 8, 21).event == 22 && on(2020, 8, 27).event == 28 && on(2020, 8, 31).event == 5 && !on(2020, 8, 20).event && !on(2020, 8, 30).event && gent.forwards == 73 &&
         gent.midfield == 74 && gent.defence == 71 && gent.stars == 3.5f && view::club_rank(w, view::team_with_id(w, 1196)) == 95;
}

// "Competition Info" of this new career, against four captured pages of the original for the same club.
bool competitions_as_captured(const pes::platform::CareerSession& s) {
  using namespace pes::ml;
  using view::CompetitionPage;
  const World& w = s.career.world;
  const auto pictures = [&](int category) {
    std::vector<uint32_t> out;
    for (const auto& c : view::competitions_of(w, category)) out.push_back(s.names.competition_picture(c.competition));
    return out;
  };
  const auto available = [&](const view::ListedCompetition& c) {
    std::vector<CompetitionPage> out;
    for (const auto& e : view::competition_entries(w, s.tables, c)) if (e.available) out.push_back(e.page);
    return out;
  };
  const auto categories = view::competition_categories(w);
  const auto clubs = view::competitions_of(w, 1), belgium = view::competitions_of(w, 8);
  return categories.size() == 22 && std::vector<int>(categories.begin(), categories.begin() + 8) == std::vector<int>{1, 8, 12, 2, 3, 5, 7, 6} &&
         pictures(1) == std::vector<uint32_t>{1, 2, 3, 4, 5, 8, 100, 101, 102} && pictures(8) == std::vector<uint32_t>{111, 111, 111, 111, 112, 113, 111} &&
         view::competition_teams(w, clubs[0]).size() == 1 && view::competition_teams(w, belgium[0]).size() == 16 &&
         available(clubs[0]) == std::vector{CompetitionPage::regulations} && available(belgium[0]) == std::vector{CompetitionPage::rankings, CompetitionPage::regulations} &&
         s.names.country(view::category_name(8).country) == "BELGIUM" && s.names.whole_competition(belgium[0].competition) == "Jupiler Pro League" &&
         s.names.competition(belgium[1].competition) == "Regular season";
}

}  // namespace

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return 77;
  int y = 0, m = 0, d = 0;
  if (argc != 4 || std::sscanf(argv[3], "%d-%d-%d", &y, &m, &d) != 3) { std::fprintf(stderr, "usage: menu_career_test <saves folder> <commands file> <last day>\n"); return 1; }
  using enum Key;
  const auto day = [](const Player& p) { return pes::ml::day_number(p.career().world.date); };
  Player p{{MenuApp({data, argv[1], "use", {}, 7}), std::ofstream(argv[2])}};
  p.saves = argv[1];
  p.typed << "chance 7\nload 1\n";
  p.press({down, right, take, down, down, take, take});   // Master League, Load, the first place
  p.wait(p.kLoading);
  if (p.app.depth() < kCareer) { std::printf("the career was not opened\n"); return 1; }
  if (!as_captured(*p.app.career())) { std::printf("the schedule or the strength of a club is not the captured one\n"); return 1; }
  if (!competitions_as_captured(*p.app.career())) { std::printf("the competitions are not the captured ones\n"); return 1; }
  p.go_through();
  const int64_t first = day(p), last = pes::ml::day_number(pes::ml::make_date(y, m, d));
  constexpr int kSilence = 36;   // a kind of music
  int stops = 0, matches = 0, silent = 0;
  std::set<int64_t> stopped_on{first};
  bool kept = false;
  while (day(p) < last) {
    if (!kept && matches > 0) {   // once, after the first match: into the second place, out of the career and in again
      p.press({right, right, right, right, right, take, take, down, take});
      p.wait(kSaving);
      p.press({back, right, take});
      p.typed << "save 2\n";
      if (p.app.depth() != 1) { std::printf("the career was not left\n"); return 1; }
      p.press({take, down, down, take, take});   // Master League has the focus still; the list stands on the place last used
      p.wait(p.kLoading);
      p.typed << "load 2\n";
      if (p.app.career()->slot != 2) { std::printf("the second place was not loaded\n"); return 1; }
      p.go_through();
      kept = true;
      p.switch_auto_save(true);
    }
    if (stops % 8 == 0) p.look_at_schedule();
    if (stops % 8 == 0) p.look_at_competitions();
    if (stops % 8 == 4) p.look_at_teams();
    if (stops % 8 == 4) p.look_at_squad();
    if (stops % 4 == 2) p.look_at_money();
    if (stops == 1 || stops == 6) p.look_at_numbers();
    if (stops == 2 || stops == 8) p.look_at_club();
    if (stops == 1) p.look_at_help();
    if (stops == 3 || stops == 9) p.look_at_manager();
    if (stops % 5 == 0) p.read_mails();
    if (pes::ml::view::calendar_view(p.career().world).match) {
      const int64_t today = day(p);
      p.press({take, down, down, down, take});   // Skip Match
      if (day(p) == today) p.press({right, take});   // the first time it asks
      ++matches;
    } else if (p.career().world.deadline_hours) {
      p.press({take, take});   // Skip One Hour
      p.typed << "hour\n";
      p.go_through();
      p.press({take, down, take, right, take});   // Next, and yes
    } else {
      p.press({take, take});   // Next
      silent += p.app.music() == kSilence;   // while the calendar's days pass
    }
    p.typed << "next\n";
    p.go_through();
    if (p.app.music() != p.app.career()->music_of_next_match()) { std::printf("the menu has not the music of the next match\n"); return 1; }
    if (p.career().world.auto_save || p.saved) p.check_auto_save();
    if (p.saved == 3 && p.career().world.auto_save) p.switch_auto_save(false);
    stopped_on.insert(day(p));
    if (++stops > 400) { std::printf("the career stands still\n"); return 1; }
  }
  // The days of negotiation he stopped on stay on the schedule, the others of the window do not (the original's schedule on 16 August still shows the 1st).
  int kept_days = 0;
  for (const auto& x : pes::ml::view::season_schedule(p.career().world, p.app.career()->tables.competitions)) {
    if (x.event != 9) continue;
    if (!stopped_on.count(pes::ml::day_number(pes::ml::make_date(x.day.year, x.day.month, x.day.day)))) { std::printf("the schedule shows a day of negotiation without a stop\n"); return 1; }
    ++kept_days;
  }
  if (kept_days == 0) { std::printf("the schedule does not keep the days of the stops\n"); return 1; }
  std::printf("by buttons: %d days, %d stops, %d matches, %d answers, %d looks at the schedule, %d at the competitions, %d at teams, %d at the mailbox, saved and loaded: %s, saved by itself on %d stops and not on %d, %d pictures\n", int(day(p) - first), stops, matches, p.answers, p.looks, p.competitions, p.teams, p.letters, kept ? "yes" : "no", p.saved, p.not_saved, p.drawn);
  std::printf("silent while days passed: %d times\n", silent);
  return matches > 0 && silent > 0 && p.answers > 0 && p.letters > 0 && p.squads > 0 && p.teams > 0 && p.numbers == 2 && p.clubs == 2 && p.helps == 1 && p.moneys > 0 && p.reports > 0 && p.managers == 2 && p.given_up == 1 && kept && p.saved == 3 && p.not_saved > 0 ? 0 : 1;
}
