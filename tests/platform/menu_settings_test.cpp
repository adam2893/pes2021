// "Settings" of the main menu by the buttons: the language of the texts is changed on its page and remembered by the program, and
// "Quit Game" asks first.
//   menu_settings_test <empty folder>      needs PES_DATA; 77 without it
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <initializer_list>
#include <stdexcept>
#include <string>

#include "file_storage.h"
#include "menu_app.h"
#include "profile.h"

using pes::platform::MenuApp;
using pes::ui::Direction;

#define SETTINGS "rrra"   // from the main menu's first button

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

struct Person {
  MenuApp app;
  uint32_t now = 90;
  bool runs = true;
  void press(const std::string& keys) {   // u d l r: the directions; a: take; b: back
    for (const char k : keys) {
      pes::platform::MenuInput in;
      if (k == 'a') in.confirm = true;
      else if (k == 'b') in.back = true;
      else in.step = pes::ui::Step{k == 'd' ? Direction::down : k == 'u' ? Direction::up : k == 'r' ? Direction::right : Direction::left, true};
      if (!runs) throw std::runtime_error("the program has ended already");
      runs = app.act(in, now);
      now += 90;
      if (app.draw(now).empty()) throw std::runtime_error("an empty picture");
    }
  }
};

}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 2) return 1;
  std::filesystem::remove_all(argv[1]);
  pes::platform::FileStorage files(argv[1]);
  const auto chosen = [&] { return pes::platform::read_profile(files).language; };
  const auto installed = pes::platform::installed_languages(data);
  CHECK(installed.size() >= 3 && installed[0].folder == std::string("eng"));
  if (fails) return 1;
  {
    Person p{MenuApp({data, argv[1], "", {}, {}})};
    p.press(SETTINGS "ddda");             // System Settings
    CHECK(p.app.depth() == 2);
    p.press("ua");                  // the last row: Language Settings, the languages of the texts
    CHECK(p.app.depth() == 3 && chosen().empty());
    p.press("a");                   // the one with the tick: back, nothing changes
    CHECK(p.app.depth() == 2 && chosen().empty());
    p.press("adda");                // another one: the list stays, in that language
    CHECK(p.app.depth() == 3 && chosen() == installed[2].folder);
    p.press("bda");                 // back to the row "Language Settings", over it to the first one, which is not there
    CHECK(p.app.depth() == 2 && p.app.title() != "PES 2021");
    p.press("b");
    CHECK(p.app.depth() == 1);
  }
  Person p{MenuApp({data, argv[1], "", {}, {}})};
  p.press(SETTINGS "dddauaua");           // the list of languages stands on the one chosen before
  CHECK(chosen() == installed[1].folder);
  p.press("bb");                 // back on the first page of the main menu, with "Settings" in focus
  p.press("adddda");             // Options
  CHECK(p.app.depth() == 2);
  p.press("dddda");              // Help: back to the main menu, with its picture in focus and no list
  CHECK(p.app.depth() == 1 && p.runs && p.app.title() == "PES 2021");
  p.press("a");
  p.press("ddddda");              // the list of the settings is open; Quit Game is its last row
  CHECK(p.app.depth() == 2 && p.runs);
  p.press("a");                     // No
  CHECK(p.app.depth() == 1 && p.runs);
  p.press("ara");                   // the question again, and yes
  CHECK(!p.runs);
  std::printf("settings by buttons: %d failures\n", fails);
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("menu_settings_test: %s\n", e.what());
  return 1;
}
