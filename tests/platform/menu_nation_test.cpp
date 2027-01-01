// A national post by the buttons of the original's screens (UI-9): the squad on the call-up day, its numbers, its plan and its schedule, then the day it
// plays. The offer is put into a new career by hand, because nobody offers one in its first summer; which offers come is tried in manager_offers.
//   menu_nation_test <saves folder with a new career in slot 1> <commands file> <not used>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdlib>

#include "button_player.h"
#include "ml/calendar.h"
#include "ml/career_view.h"
#include "ml/date.h"
#include "ml/manager_offers.h"
#include "ml/national_squads.h"
#include "ml/regulation_queries.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static int play(char** argv) {
  using enum Key;
  ButtonPlayer p{MenuApp({std::getenv("PES_DATA"), argv[1], "use", {}, 7}), std::ofstream(argv[2])};
  p.press({down, right, take, down, down, take, take});   // Master League, Load, the first place
  p.wait(p.kLoading);
  p.typed << "chance 7\nload 1\n";
  p.go_through();
  p.typed.close();
  World& w = p.app.career()->career.world;
  const MlTables& t = p.app.career()->tables;
  const auto at = [&](size_t over, const char* page) {
    if (p.app.depth() != kCareer + over) throw std::runtime_error(std::string("not opened or not left: ") + page + ", depth " + std::to_string(p.app.depth()));
  };
  const auto next = [&] { p.press({take, take}); };   // the first entry of the first tab
  const auto go_on = [&] {   // to the next stop, whatever the day asks
    const uint32_t today = w.date;
    if (view::calendar_view(w).match) p.press({take, down, down, down, take});   // Skip Match
    else if (w.deadline_hours) p.press({take, down, take});                      // Next
    else next();
    for (int n = 0; w.date == today && n < 4; ++n) p.press({right, take});       // yes, to every question before it
    p.go_through();
    if (w.date == today) throw std::runtime_error("time does not go on");
  };

  // No national team yet: the submenu is not there to be taken.
  const auto nation = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return x.national && nation_group(w, x.handle) == 0 && x.roster.size() == 23; });
  const uint32_t his = nation->handle;
  w.manager_offers.nations.push_back({his, w.date, w.date});
  CHECK(choose_offer(w, his));
  while (!may_choose_national_squad(w)) {
    if (date_before(make_date(2020, 8, 20), w.date)) throw std::runtime_error("no call-up day");
    go_on();
  }
  CHECK(w.national_job == his && w.date == make_date(2020, 8, 20));

  // The question of the day; "No" leaves everything as it is.
  next();
  at(1, "the question of the call-up day");
  p.press({take});
  at(0, "the question of the call-up day");
  CHECK(w.date == make_date(2020, 8, 20));
  p.press({back});

  // National Team selection: the first man of the squad for the second candidate.
  p.press({right, take, up, take});
  at(1, "National Teams");
  p.press({down, take});
  at(3, "the selection with its explanation");
  p.press({take});
  const Team& team = *w.team_of(his);
  const auto squad = team.roster;
  const auto candidates = national_candidates(w);
  p.press({take});
  at(3, "the candidates");
  p.press({down, back});
  CHECK(team.roster == squad);
  p.press({take, down, take});
  at(2, "the candidates");
  CHECK(team.roster.size() == squad.size() && team.roster.back() == candidates[1]);
  CHECK(std::find(team.roster.begin(), team.roster.end(), squad[0]) == team.roster.end());
  p.press({back});

  // Edit Squad Number: the first two numbers change sides.
  const auto holder = [&](uint16_t n) { return *std::find_if(team.roster.begin(), team.roster.end(), [&](uint32_t one) { return w.players[one].nation_shirt == n; }); };
  const uint32_t one = holder(1), two = holder(2);
  const uint16_t club_number = w.players[one].shirt;
  p.press({down, take});
  at(2, "the numbers");
  p.press({take, right, take});
  CHECK(holder(1) == two && holder(2) == one && w.players[one].shirt == club_number);
  p.press({back});

  // Its schedule and its plan, to look at.
  p.press({down, take});
  at(2, "the schedule");
  CHECK(!view::national_schedule(w, t.competitions).empty());
  p.press({down, back, down, take});
  CHECK(p.app.depth() >= kCareer + 2);
  p.press(take, 8);   // the explanations of a first visit
  for (int n = 0; p.app.depth() > kCareer + 1; ++n) {
    if (n > 20) throw std::runtime_error("the plan was not left");
    p.press({back});
  }
  p.press({back, left});
  at(0, "National Teams");

  // On to the day it plays.
  const auto plays = [&] {
    const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return x.date == w.date && (x.home == his || x.away == his); });
    return m == w.matches.end() ? nullptr : &*m;
  };
  while (!plays()) {
    if (date_before(make_date(2020, 9, 30), w.date)) throw std::runtime_error("his national team does not play");
    go_on();
  }
  p.press({right, take, up, take});
  at(1, "Club Team");
  p.press({back, left});
  at(0, "Club Team");
  const uint32_t day = w.date, record = plays()->record;
  go_on();
  const auto played = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.record == record; });
  CHECK(w.date != day && played != w.matches.end() && played->home_goals >= 0);
  std::printf("a national post by buttons: %d failures, match on %08x\n", fails, day);
  return fails != 0;
}

int main(int argc, char** argv) {
  if (!std::getenv("PES_DATA")) return 77;
  if (argc != 4) return 1;
  try { return play(argv); }
  catch (const std::exception& e) { std::printf("menu_nation_test: %s\n", e.what()); return 1; }
}
