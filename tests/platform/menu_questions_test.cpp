// The questions before time goes on, by the buttons: "no" and "return" leave the career as it is, "yes" and "Accept Offer" go on. The days and the bid are put
// into a new career by hand, because none comes by itself in its first weeks; the rules themselves are tried in user_incoming.
//   menu_questions_test <saves folder with a new career in slot 1> <commands file> <not used>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdlib>

#include "button_player.h"
#include "ml/calendar.h"
#include "ml/date.h"
#include "ml/career_view.h"
#include "ml/going_on.h"
#include "ml/messages.h"
#include "ml/user_incoming.h"
#include "ml/user_tracker.h"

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
  CHECK(p.letters == 1);   // the welcome
  World& w = p.app.career()->career.world;
  const MlTables& t = p.app.career()->tables;
  const auto next = [&] { p.press({take, take}); };       // Next
  const auto close = [&] { while (p.app.depth() > kCareer) p.press({take}); };

  // The last day of the offers: he stays, or not yet.
  uint32_t today = w.date;
  calendar_add(w, 26, today);
  next();
  CHECK(p.app.depth() == kCareer + 1 && w.date == today);
  p.press({take});           // No
  CHECK(p.app.depth() == kCareer && w.date == today);
  p.press({take});           // the entry again: the menu has stayed open
  CHECK(p.app.depth() == kCareer + 1);
  p.press({right, take});    // Yes
  CHECK(w.date != today);
  close();

  // Another club pays the full release fee.
  today = w.date;
  uint32_t player = 0;
  for (const uint32_t one : w.user_team()->roster)
    if (const Contract* c = find_entry(w.deals, one); c && c->offer_value > 0) player = one;
  CHECK(player != 0);
  const auto buyer = std::find_if(w.teams.begin(), w.teams.end(), [&](const Team& x) { return !x.national && !x.user && x.roster.size() > 20; });
  pes::scout::PassDeal bid;
  bid.player = player, bid.seller = w.manager_club, bid.buyer = buyer->handle;
  bid.transfer = true;
  bid.fee = find_entry(w.deals, player)->offer_value;
  bid.contract_end = make_date(2023, 6, 30);
  bid.wage = 10000;
  DealsReport r;
  CHECK(post_incoming_offer(w, t, bid, today, &p.app.career()->career.rng, &r).posted);
  CHECK(before_going_on(w, t, GoingOn::day).has_value());
  const auto still = [&] { return talks_state(w, 1, player) == TalksState::offered && w.date == today; };
  next();
  CHECK(p.app.depth() == kCareer + 1);
  p.press({take});           // Return
  CHECK(p.app.depth() == kCareer && still());
  p.press({take, right, take});   // Accept Offer
  CHECK(w.date != today && !before_going_on(w, t, GoingOn::day));
  close();
  const auto& squad = w.user_team()->roster;
  CHECK(std::find(squad.begin(), squad.end(), player) == squad.end() || talks_state(w, 1, player) == TalksState::agreed);
  std::printf("questions by buttons: %d failures, %d letters\n", fails, p.letters);
  return fails != 0;
}

int main(int argc, char** argv) {
  if (!std::getenv("PES_DATA")) return 77;
  if (argc != 4) return 1;
  try { return play(argv); }
  catch (const std::exception& e) { std::printf("menu_questions_test: %s\n", e.what()); return 1; }
}
