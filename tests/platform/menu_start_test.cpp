// "New" by the buttons of its pages, each written down as the typed command for the same career (UI-6, acceptance 1).
//   menu_start_test <saves folder with a career in slot 1> <commands file> <unused>      needs PES_DATA; 77 without it
#include <cstdio>
#include <cstdlib>
#include <random>
#include <stdexcept>
#include <string>

#include "button_player.h"
#include "ml/career_view.h"

namespace {

using namespace pes::ml;

[[noreturn]] void wrong(const std::string& what) { throw std::runtime_error(what); }

struct Beginner : ButtonPlayer {
  void at(size_t depth, const std::string& page) { if (app.depth() != depth) wrong("not opened or not left: " + page + ", " + std::to_string(app.depth()) + " pages"); }
  // Master League > New, from the main menu's first button.
  void open() { press({Key::down, Key::right, Key::take, Key::down, Key::take}); at(2, "the kind of line-up"); }
  // To the managers, by the club's group and its place in it.
  void club(size_t group, size_t place) {
    press({Key::take, Key::take});                       // its window with the notice that a career goes over years
    press(Key::down, group), press({Key::take});
    press(Key::down, place), press({Key::take});
  }
  void manager(size_t place) { press(Key::down, place), press({Key::take, Key::take}); }   // and the window over his settings
  void begun(uint32_t chance, const std::string& command, const std::string& name) {
    if (!app.career()->open) wrong("no career has begun, " + std::to_string(app.depth()) + " pages");
    if (app.career()->manager != name) wrong("the manager is called " + app.career()->manager);
    const World& w = career().world;
    std::printf("%s, %s, stands on %u-%02u-%02u\n", app.career()->names.team(view::manager_view(w).club).c_str(), name.c_str(), w.date & 0xFFFF, w.date >> 16 & 0xFF, w.date >> 24);
    std::mt19937 lots(chance);                           // as CareerSession::chance: four words of the first generator, then the two seeds
    lots.discard(4);
    const uint32_t second = uint32_t(lots()), seed = uint32_t(lots());
    typed << "new " << command << " seed=" << seed << " seed2=" << second << " sure=yes\n";
    if (w.date != 0x010707E4) typed << "next\n";         // the pages go on to the career's first stop
    go_through();
  }
};

}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 4) return 2;
  std::ofstream commands(argv[2]);
  {
    // Everything as the pages offer it: the first club of the first league, the first manager.
    Beginner p{{MenuApp({data, argv[1], "use", {}, 7}), std::ofstream()}};
    p.typed.swap(commands);
    p.open(), p.club(0, 0), p.manager(0);
    p.press({Key::take, Key::take});                     // both pages begin on their button
    p.begun(7, "174 manager=136021 country=236", "GUARDIOLA");
    p.typed.swap(commands);
  }
  {
    // Everything changed: a legend, his name, country and clothes, all nine general settings, the Master League's own players, a club that has to choose a league.
    Beginner p{{MenuApp({data, argv[1], "use", {}, 8}), std::ofstream()}};
    p.typed.swap(commands);
    p.open(), p.press({Key::right});
    p.club(17, 0);
    p.press({Key::take}), p.press({Key::down, Key::take});   // "Select a league to join", then the second of them
    p.manager(2);
    p.press({Key::up, Key::right});                      // "Match Attire"
    p.press({Key::up, Key::take, Key::down, Key::take, Key::down, Key::take});
    p.press({Key::up, Key::take});
    MenuInput rub;
    rub.erase = true;
    for (int n = 0; n < 20; ++n) p.app.act(rub, p.now += 90);
    p.type("Alex Stone");
    p.press({Key::take}), p.press(Key::down, 3), p.press({Key::take});
    for (const Key by : {Key::right, Key::right, Key::right, Key::left, Key::right, Key::right, Key::right, Key::left, Key::right}) p.press({Key::up, by});
    p.press({Key::up, Key::take});                       // over the first row to the button
    p.begun(8, "270 lineup=original league=141 manager=136022 name=\"Alex Stone\" country=45 attire=shirt transfers=3 negotiation=1 budget=3 window=off"
               " salaries=weekly level=1 minutes=11 currency=euro stops=never", "Alex Stone");
    // And again in the career that runs, where the focus passes over the first window and the currency.
    p.press(Key::right, 5), p.press({Key::take}), p.press({Key::up, Key::take});   // System > General Settings, its last entry
    p.at(kCareer + 1, "General Settings");
    for (const Key by : {Key::right, Key::right, Key::left, Key::right, Key::right, Key::left, Key::right}) p.press({by, Key::down});
    p.press({Key::back});
    p.typed << "settings transfers=4 negotiation=2 budget=2 salaries=annual level=2 minutes=10 stops=every\n";
    p.check();
    p.typed.swap(commands);
  }
  return 0;
} catch (const std::exception& e) {
  std::printf("menu_start: %s\n", e.what());
  return 1;
}
