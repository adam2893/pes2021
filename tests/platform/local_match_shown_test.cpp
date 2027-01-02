// The joint of the three parts (docs/integration.md): from the main menu by the buttons of Local Match to the running match engine, drawn with the two chosen
// clubs, in the kit the user took, and back to the match's menu without a result.
//   local_match_shown_test <empty folder> [<pictures> <bmp>]      needs PES_DATA; 77 without it. With a picture: what the window shows at the end
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <memory>
#include <string>

#include "match/setup_teams.h"
#include "match_demonstration.h"
#include "match_scene.h"
#include "menu_app.h"
#include "menu_window.h"
#include "practice.h"

using namespace pes;
using namespace pes::platform;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return std::puts("skipped: PES_DATA is not set"), 77;
  if (argc < 2) return 2;
  std::filesystem::remove_all(argv[1]);
  std::shared_ptr<const match::Setup> given;
  MenuApp::Options o{.data_dir = data, .saves_dir = argv[1], .language = "eng", .background = {}, .chance = 5};
  o.show_match = [&](Pages& pages, const CareerSession& session, std::shared_ptr<const match::Setup> setup, uint32_t now) {
    given = setup;
    open_demonstration(pages, session, "", std::move(setup), now);
  };
  MenuApp app(o);
  uint32_t now = 90;
  const auto press = [&](char key) {
    MenuInput in;
    in.confirm = key == 'a', in.back = key == 'b';
    if (key == 'l' || key == 'r' || key == 'd') in.step = ui::Step{key == 'l' ? ui::Direction::left : key == 'r' ? ui::Direction::right : ui::Direction::down, true};
    CHECK(app.act(in, now));
    now += 90;
  };
  for (const char key : std::string("aa" "a" "a")) press(key);      // Kick Off, Local Match; the sides; the question about the live update
  for (const char key : std::string("dddda" "ddda" "ddddddddda" "a")) press(key);   // both leagues and their clubs, as in menu_local_match
  const size_t menu = app.depth();
  CHECK(menu == 4);
  for (const char key : std::string("llarbrr")) press(key);   // Strip: the home side puts on another
  press('a');
  for (int n = 0; n < 8 && !app.stage(); ++n) press('.');    // the page with a tip
  CHECK(given && app.stage() && app.depth() == menu + 1);
  if (given) {
    const Lineup shown = lineup_of(*given, [](size_t, const match::SetupPlayer& p) { return Lineup::Man{p.id, 1, ""}; });
    CHECK(shown.sides[0].team == given->sides[0].id && shown.sides[1].team == given->sides[1].id && shown.sides[0].team != shown.sides[1].team);
    CHECK(given->sides[0].strip && shown.sides[0].strip == *given->sides[0].strip && shown.sides[1].strip == given->sides[1].strip.value_or(0));
    // The engine and the picture know the same man by the same number.
    const match::MatchTeams plays = match::teams_of(*given, kPitch);
    for (size_t n = 0; n < 22; ++n) CHECK(plays.plays[n] && plays.traits[n].number == shown.sides[n / 11].men[n % 11].id);
    std::printf("teams %u and %u, kits %d and %d, stadium %d\n", shown.sides[0].team, shown.sides[1].team, shown.sides[0].strip, shown.sides[1].strip, given->stadium);
  }
  if (argc > 3 && app.stage()) {
    MenuWindow w;
    w.frames = std::atol(argv[2]), w.snapshot = argv[3];
    const uint32_t from = now;
    w.act = [&](const MenuInput& in, uint32_t at) { return app.act(in, from + at); };
    w.draw = [&](uint32_t at) { return app.draw(from + at); };
    w.stage = [&] { return app.stage(); };
    return run_menu_window(w);
  }
  for (int n = 0; n < 4; ++n) press('a');                     // nothing ends the match by itself
  CHECK(app.stage());
  press('b');
  for (int n = 0; n < 4; ++n) press('.');
  CHECK(!app.stage() && app.depth() == menu);                 // no result, no page of one
  if (!fails) std::puts("from Local Match to the match and back: as it should be");
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("FAIL: %s\n", e.what());
  return 1;
}
