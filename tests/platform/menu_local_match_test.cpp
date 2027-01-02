// "Local Match" by the buttons: the sides, the question about the live update, both teams, the menu before the match with its pages, kick-off with a result and
// the three ways on from there. The elevens, their order, the captains and the numbers are those the original showed (lab, FINDINGS 2027-01-02).
//   menu_local_match_test <empty folder>      needs PES_DATA; 77 without it
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "file_storage.h"
#include "match/match_interface.h"
#include "menu/lineup_order.h"
#include "menu_app.h"
#include "ml/career_view.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "profile.h"

using pes::platform::MenuApp;
using pes::ui::Direction;
namespace menu = pes::menu;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

struct Person {
  MenuApp app;
  uint32_t now = 90;
  void press(const std::string& keys) {   // u d l r: the directions; a: take; b: back; x, y: the left and the upper button; t: a trigger; s: a shoulder button; h: the help button; .: nothing
    for (const char k : keys) {
      pes::platform::MenuInput in;
      if (k == 'a') in.confirm = true;
      else if (k == 'b') in.back = true;
      else if (k == 'x') in.x = true;
      else if (k == 'y') in.y = true;
      else if (k == 't') in.trigger = 1;
      else if (k == 's') in.turn = 1;
      else if (k == 'h') in.help = true;
      else if (k != '.') in.step = pes::ui::Step{k == 'd' ? Direction::down : k == 'u' ? Direction::up : k == 'r' ? Direction::right : Direction::left, true};
      if (!app.act(in, now)) throw std::runtime_error("the program has ended");
      now += 90;
      if (app.draw(now).empty()) throw std::runtime_error("an empty picture");
    }
  }
  void kick_off() {   // and the page with a tip, until the match is there
    press("a");
    for (int n = 0; n < 8 && app.title().find("stand-in") == std::string::npos; ++n) press(".");
  }
};

std::vector<std::string> listed(const pes::platform::CareerSession& s, uint32_t id) {
  const pes::ml::World& w = s.career.world;
  for (const pes::ml::Team& t : w.teams) {
    if (pes::ml::view::team_id(t.handle) != id) continue;
    const auto v = pes::ml::view::team_view(w, t.handle);
    std::array<int, 11> positions;
    for (size_t i = 0; i < 11; ++i) positions[i] = int(v.formation[i]);
    std::vector<std::string> out;
    for (const size_t i : menu::match_menu_order(positions)) {
      const uint32_t p = v.squad.at(size_t(v.places[i]));
      out.push_back(s.names.listed_player(w, p) + (v.places[i] == v.captain ? " (C)" : ""));
    }
    return out;
  }
  return {};
}

// The two drawn squads are the last teams: each has 24 men, and nobody is in both.
bool squads_differ(const pes::platform::CareerSession& s) {
  const auto& teams = s.career.world.teams;
  std::set<uint32_t> all;
  size_t men = 0;
  for (size_t i = teams.size() - 2; i < teams.size(); ++i) {
    men += teams[i].roster.size();
    all.insert(teams[i].roster.begin(), teams[i].roster.end());
  }
  return men == 48 && all.size() == 48;
}

}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 2) return 1;
  std::filesystem::remove_all(argv[1]);
  pes::platform::FileStorage files(argv[1]);
  const auto profile = [&] { return pes::platform::read_profile(files); };
  MenuApp::Options o{data, argv[1], "eng", {}, 5};
  Person p{MenuApp(o)};

  p.press("aa");                              // Kick Off, Local Match: the sides
  CHECK(p.app.depth() == 2);
  p.press("rylyt");                           // to the other side, the coach there and off again by going home, the next user
  p.press("xddrb");                           // "Edit Personal Preset" of that user, one row changed, back to the sides
  CHECK(p.app.depth() == 2 && profile().settings.presets[1].rows != menu::first_preset().rows);
  p.press("a");                               // the question about the live update, over an empty page
  CHECK(p.app.depth() == 4);
  p.press("b");                               // back
  CHECK(p.app.depth() == 2);
  p.press("a");                               // it is not put again: the teams
  CHECK(p.app.depth() == 3);
  p.press("dddda" "ddda");                    // the fifth league, its fourth club: Dijon stands ready
  p.press("b" "a");                           // given back and taken again
  p.press("ddddddddda" "a");                  // for the away side the tenth league's first club
  CHECK(p.app.depth() == 4);
  const pes::platform::CareerSession* s = p.app.career();
  if (!s) throw std::runtime_error("no session");
  CHECK(!s->open);
  CHECK((listed(*s, 1328) == std::vector<std::string>{"A. GOMIS", "B. ÉCUÉLÉ MANGA (C)", "S. COULIBALY", "H. MENDYL", "F. CHAFIK", "R. AMALFITANO", "D. NDONG", "M. CHOUIAR",
                                                      "MAMA BALDÉ", "Y. BENZIA", "JÚLIO TAVARES"}));
  CHECK((listed(*s, 1973) == std::vector<std::string>{"ANDRÉ MOREIRA", "GONÇALO SILVA (C)", "C. AKAS", "NUNO COELHO", "NILTON VARELA", "TIAGO ESGAIO", "ANDRÉ SANTOS", "SHOW",
                                                      "S. VARELA", "LICÁ", "M. CASSIERRA"}));
  for (const pes::ml::Team& t : s->career.world.teams) {   // Costa Rica's numbers, as on the page after its match
    if (pes::ml::view::team_id(t.handle) != 42) continue;
    const int numbers[] = {1, 19, 3, 15, 4, 22, 20, 5, 17, 12, 9};
    for (size_t i = 0; i < 11; ++i) CHECK(s->career.world.players[t.roster.at(i)].nation_shirt == numbers[i]);
  }

  p.press("b" "b");                           // leave? "return" is "No"
  CHECK(p.app.depth() == 4);
  p.press("ll" "a" "rdlur" "b" "r");           // Strip: both sides put on others
  CHECK(p.app.depth() == 4);
  p.press("a" "dr" "b");                      // Stadium: by day
  p.press("rrr" "a" "r" "dr" "b");            // General Settings: a higher level, a longer match
  p.press("r" "ab" "r" "a");                  // Camera Settings; System Settings
  CHECK(p.app.depth() > 4);
  p.press("b");
  while (p.app.depth() > 4) p.press("b");
  p.press("lll" "a");                         // Game Plan: the question about the simple settings, then the page itself
  CHECK(p.app.depth() > 4);
  p.press("aa");
  CHECK(p.app.depth() > 4);
  for (int i = 0; i < 4 && p.app.depth() > 4; ++i) p.press("b");
  CHECK(p.app.depth() == 4);
  CHECK(profile().matches.places.empty());     // nothing is remembered before a match
  p.press("l");
  p.kick_off();
  CHECK(p.app.depth() == 5);
  CHECK(p.app.title().find("stand-in") != std::string::npos);
  const menu::MatchMemory memory = profile().matches;
  CHECK(memory.rules.level == 3 && memory.rules.minutes == 11);
  CHECK(memory.places.size() == 1 && memory.places.at(0).ground == menu::kHomeGround && memory.places.at(0).hour == menu::Hour::day && memory.balls.size() == 1);
  p.press("h" "a" "h");                       // the picture without the page: nothing else can be taken until it is back
  CHECK(p.app.depth() == 5);
  p.press("a" "b");                           // Rematch: its menu, which has no way back
  CHECK(p.app.depth() == 6);
  p.press("d" "a");                           // Game Plan
  CHECK(p.app.depth() > 6);
  for (int i = 0; i < 4 && p.app.depth() > 6; ++i) p.press("b");
  CHECK(p.app.depth() == 6);
  p.press("u");                               // Start Match
  p.kick_off();
  CHECK(p.app.depth() == 5);
  p.press("a" "u" "a");                       // Return to Top Menu: no question
  CHECK(p.app.depth() == 1);
  p.press("aaaaaaa");                         // the same teams once more
  CHECK(p.app.depth() == 4);
  p.kick_off();
  CHECK(p.app.depth() == 5);
  p.press("ra");                              // Select Team: the away side's club has the focus
  CHECK(p.app.depth() == 3);
  p.press("a");
  CHECK(p.app.depth() == 4);
  p.kick_off();
  p.press("rra");                             // Top Menu
  CHECK(p.app.depth() == 1);

  // Who shows the match gets all that the pages chose, and no result comes: the menu of the match stays.
  std::shared_ptr<const pes::match::Setup> shown;
  p.app.career()->shown_match = [&](pes::platform::Pages&, std::shared_ptr<const pes::match::Setup> setup, uint32_t) { shown = std::move(setup); };
  p.press("aaaaaaa");
  CHECK(p.app.depth() == 4);
  p.press("ll" "a" "r" "b" "rr");              // Strip: the home side puts on another
  p.kick_off();
  CHECK(p.app.depth() == 4 && shown);
  if (shown) {
    const auto& [home, away] = shown->sides;
    CHECK(home.strip && away.strip && home.pads == std::vector<int>{0} && away.pads.empty() && !home.coached && !away.coached);
    CHECK(shown->ball.value_or(0) > 0 && shown->grass && shown->injuries && shown->stadium > 0 && shown->weather && shown->wet_pitch);
    CHECK(shown->level == memory.rules.level && shown->length == memory.rules.minutes && shown->substitutions == memory.rules.substitutions);
    CHECK(home.squad.size() >= 11 && away.squad.size() >= 11 && home.tactics != away.tactics);
  }
  p.app.career()->shown_match = nullptr;
  p.kick_off();
  p.press("rra");
  CHECK(p.app.depth() == 1);

  p.press("aa" "a");                          // once more: no question
  CHECK(p.app.depth() == 3);
  p.press("aaaa");                            // the leagues and in them the teams of before have the focus
  CHECK(p.app.depth() == 4 && (profile().matches.teams == std::array<uint32_t, 2>{1328, 1973}));
  p.press("b" "ra" "b" "b" "b");              // back to the leagues of the home side
  CHECK(p.app.depth() == 3);
  p.press("y" "a" "y" "a");                   // two random teams
  CHECK(p.app.depth() == 4 && (profile().matches.teams != std::array<uint32_t, 2>{1328, 1973}));
  p.press("b" "ra");                          // and back by "Yes": the teams, then home's list, the leagues, the sides, the main menu
  CHECK(p.app.depth() == 3);
  p.press("b" "b" "b" "b");
  CHECK(p.app.depth() == 2);
  p.press("b");
  CHECK(p.app.depth() == 1);

  p.press("ada");                             // "Local Match (UEFA EURO 2020)": Europe's national teams at once, its grounds and its ball
  CHECK(p.app.depth() == 2);
  p.press("a" "a" "da");
  CHECK(p.app.depth() == 4);
  p.press("la" "ldr" "b" "rrra" "b" "ll");     // one of its grounds by day
  p.kick_off();
  CHECK(p.app.depth() == 5);
  CHECK(profile().matches.places.at(0).ground == 60 && profile().matches.balls.size() == 2);
  p.press("ra" "b" "b");                      // the teams, home's, and no leagues before them
  CHECK(p.app.depth() == 2);
  p.press("b");
  CHECK(p.app.depth() == 1);

  // "Random Selection Match": base teams, categories, rounds, the drawn squads, one trade, the match menu and the match; then without a trade.
  p.press("addda" "a");                       // the window about the base teams
  CHECK(p.app.depth() == 4);
  p.press("a" "aaaa");                        // the first club of the first league for both; the window about the categories
  CHECK(p.app.depth() == 5);
  p.press("......" "a" "aaaa");                // it stays until it is confirmed; home's first line is a team
  CHECK(p.app.depth() == 4);
  p.press("uaua");                            // the players of one team are not enough
  CHECK(p.app.depth() == 5);
  p.press("a" "b" "dx" "uaa");                // back at home his line is cleared: "Trade Settings"
  CHECK(p.app.depth() == 5);
  p.press("a" "a");                           // the squads come in, all at once
  CHECK(p.app.depth() == 6);
  p.press("a");                               // the first round begins with a window
  CHECK(p.app.depth() == 7);
  p.press("a" "y" "tdst" "b");                // his opponent's squad; the details of one, another page, the next one, the other side
  CHECK(p.app.depth() == 6);
  p.press("b" "a");                           // leave? "No"
  CHECK(p.app.depth() == 6);
  p.press("a" "u" "a" "a");                   // the best of them is wanted
  p.press("a" "u" "a" "a");                   // the best of his own is protected
  p.press("a" "u" "a");                       // the next one is unwanted
  CHECK(p.app.depth() == 7);
  p.press("a" "a" "a");                       // on to the results, what both wanted, what came of it
  CHECK(p.app.depth() == 6);
  p.press("..");                              // they change places: "Trading has ended."
  CHECK(p.app.depth() == 7);
  p.press("a");
  CHECK(p.app.depth() == 7 && squads_differ(*p.app.career()));
  p.kick_off();
  CHECK(p.app.depth() == 8 && p.app.title().find("stand-in") != std::string::npos);
  p.press("ra");                              // "Select Base Team"
  CHECK(p.app.depth() == 3);
  p.press("a" "." "a");                       // the same base teams; the categories are empty again
  p.press("uaua" "ulda" "a");                 // no round: when all are there it goes on by itself
  p.press(".");
  CHECK(p.app.depth() == 7);
  p.press("......");                          // and so does the window
  CHECK(p.app.depth() == 7 && squads_differ(*p.app.career()));
  p.press("b" "ra");                          // leave? "Yes": the base teams
  CHECK(p.app.depth() == 3);
  p.press("bbbbb");
  CHECK(p.app.depth() == 1);

  // "Save Team Data" in a career, and that team as "User Data" against itself from the file and against a club.
  {
    pes::platform::CareerSession c(data, argv[1], "eng");
    const pes::ml::World w = pes::platform::world_before_career(c.vfs, c.exe);
    const auto club = std::find_if(w.teams.begin(), w.teams.end(), [&](const pes::ml::Team& t) { return c.names.team(t.handle) == "ANDERLECHT"; });
    c.begin(pes::ml::view::team_id(club->handle), {.coach = pes::platform::career_coach_pool(c.vfs).records.at(0).id}, "SOMEBODY", 5);
    c.save(1);
  }
  Person q{MenuApp(o)};
  q.press("dr" "a" "dd" "a" "a" "...." "a");   // Master League, Load, the first save; the first day's window
  const pes::platform::CareerSession* career = q.app.career();
  CHECK(career && career->open);
  const size_t menu_depth = q.app.depth();
  q.press("rrrrr" "a" "dd" "a");
  CHECK(q.app.depth() == menu_depth + 1);
  q.press("a" "....");                        // the first place
  CHECK(q.app.depth() == menu_depth && files.read("team_career_0001.sav"));
  const pes::ml::World saved = career->career.world;
  q.press("b" "ra" "..");
  CHECK(q.app.depth() == 1);
  q.press("ul" "aaa" "ra" "a");               // the live update, Yes: there is no service, said in two messages
  CHECK(q.app.depth() > 3);
  q.press("a");                               // the teams
  CHECK(q.app.depth() == 3);
  q.press("dddddddddddddddddddddddddddddddddddddddd" "a" "dddddddddddddddddddddddddddddddddddddddd" "a");
  CHECK(q.app.depth() == 5);                  // "Load Home Team Data."
  q.press("a" "b");                           // back from the list: the teams
  CHECK(q.app.depth() == 3);
  q.press("a" "a" "a" "...." "a" "a" "....");   // both sides from the file
  CHECK(q.app.depth() == 4);
  {
    const pes::ml::World& w = q.app.career()->career.world;
    const pes::ml::Team *own = saved.team_of(pes::ml::view::manager_view(saved).club), *home = &w.teams.at(w.teams.size() - 2), *away = &w.teams.back();
    CHECK(own && own->roster.size() == home->roster.size() && home->slots == own->slots && away->slots == own->slots);
    for (size_t i = 0; own && i < own->roster.size(); ++i) {
      const pes::ml::Player &was = saved.players.at(own->roster[i]), &is = w.players.at(home->roster.at(i));
      CHECK(is.id30 == was.id30 && is.age == was.age && is.days_out == 0 && is.stamina == 100 && w.dev.at(home->roster[i]).f == saved.dev.at(own->roster[i]).f);
      CHECK(home->roster[i] != away->roster.at(i));
    }
  }
  q.kick_off();
  CHECK(q.app.depth() == 5 && q.app.title().find("stand-in") != std::string::npos);
  q.press("ra");                              // "Select Team"
  CHECK(q.app.depth() == 3);
  q.press("b" "uuuuuuuu" "aa" "uuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuuu" "aa");   // two teams of the game again
  CHECK(q.app.depth() == 4);
  const size_t with_files = saved.teams.size() + 7;
  CHECK(q.app.career()->career.world.teams.size() == with_files);
  std::printf("a local match by buttons: %d failures\n", fails);
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("menu_local_match_test: %s\n", e.what());
  return 1;
}
