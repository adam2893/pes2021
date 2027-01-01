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
using pes::menu::SettingPage;
using pes::ui::Direction;
namespace menu = pes::menu;

#define SETTINGS "rrra"   // from the main menu's first button
constexpr size_t kRows = 3;   // pages while the system settings are open: the main menu, the page that writes them, their list

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

struct Person {
  MenuApp app;
  uint32_t now = 90;
  bool runs = true;
  void press(const std::string& keys) {   // u d l r: the directions; a: take; b: back; y: the upper button
    for (const char k : keys) {
      pes::platform::MenuInput in;
      if (k == 'a') in.confirm = true;
      else if (k == 'b') in.back = true;
      else if (k == 'y') in.y = true;
      else in.step = pes::ui::Step{k == 'd' ? Direction::down : k == 'u' ? Direction::up : k == 'r' ? Direction::right : Direction::left, true};
      if (!runs) throw std::runtime_error("the program has ended already");
      runs = app.act(in, now);
      now += 90;
      if (app.draw(now).empty()) throw std::runtime_error("an empty picture");
    }
  }
  void wait(int pictures) { while (pictures--) runs = app.act({}, now++), (void)app.draw(now); }
};

// From the title through the questions of a first start, and the second start without them.
void starts(const char* data, const std::string& folder) {
  std::filesystem::remove_all(folder);
  pes::platform::FileStorage files(folder);
  MenuApp::Options o{data, folder, "", {}, {}};
  o.title = true;
  {
    Person p{MenuApp(o)};
    CHECK(p.app.depth() == 1);
    p.press("a");                 // nothing: the sign of the company
    const pes::ui::DrawList sign = p.app.draw(p.now);
    CHECK(sign.size() == 3 && sign.back().image && sign.back().mul[3] == 1);   // over the dark its ground and the sign, both in full
    p.wait(260);
    p.press("a");                 // any button: the letters go
    p.wait(60);
    CHECK(p.app.depth() == 2);    // the languages
    p.press("b");
    CHECK(p.app.depth() == 2);    // no way back from there
    p.press("da");                // American English: everything is made again in it
    CHECK(p.app.depth() == 4 && pes::platform::read_profile(files).language == "use");
    p.press("a");                 // OK under the words about the two kinds
    p.press("b");
    CHECK(p.app.depth() == 2);    // back to the languages
    p.press("aa");
    p.press("ra");                // Alternate: the commands, with OK in focus
    p.press("b");
    p.press("aa");                // Alternate once more, and OK: the brightness
    p.press("a");
    p.press("a");                 // the words about saving
    CHECK(pes::platform::read_profile(files).settings.started);
    p.press("a");                 // and about the servers
    CHECK(p.app.depth() == 1 && p.app.title() == "PES 2021");
    CHECK(pes::platform::read_profile(files).settings.presets[0].rows[0] == 1);
  }
  Person p{MenuApp(o)};
  p.wait(260);
  p.press("d");
  p.wait(60);
  p.press("a");                   // the words about the servers
  CHECK(p.app.depth() == 1);
  p.press("rada");                // an entry of eFootball: a test, the same words, and back
  p.wait(200);
  CHECK(p.app.depth() == 3);
  p.press("a");
  CHECK(p.app.depth() == 1 && p.app.title() == "PES 2021" && p.runs);
}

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
    CHECK(p.app.depth() == kRows);
    p.press("ua");                  // the last row: Language Settings, the languages of the texts
    CHECK(p.app.depth() == kRows + 1 && chosen().empty());
    p.press("a");                   // the one with the tick: back, nothing changes
    CHECK(p.app.depth() == kRows && chosen().empty());
    p.press("adda");                // another one: the list stays, in that language
    CHECK(p.app.depth() == kRows + 1 && chosen() == installed[2].folder);
    p.press("bda");                 // back to the row "Language Settings", over it to the first one: the themes
    CHECK(p.app.depth() == kRows + 1 && p.app.title() == "PES 2021");
    p.press("dab");                 // Arsenal's
    CHECK(pes::platform::read_profile(files).settings.theme == 0);   // nothing is written before the list is left
    p.press("dabdabdarbdalbdaldrbdalbdarbdarb");   // camera, match screen, audio, speed, brightness, video, vibration, official competition: one change or none
    CHECK(p.app.depth() == kRows && p.app.title() == "PES 2021");
    p.press("b");
    p.wait(70);                     // the window that names the file
    CHECK(p.app.depth() == 1);
    const auto s = pes::platform::read_profile(files).settings;
    CHECK(s.theme == 1 && s.theme_seen && s.get(SettingPage::audio, 0) == 15 && s.get(SettingPage::game_speed, 0) == 1);
    CHECK(s.get(SettingPage::brightness, 0) == 49 && s.get(SettingPage::brightness, 1) == 51);
    CHECK(s.get(SettingPage::video, 0) == 0 && s.get(SettingPage::vibration, 0) == 1 && s.get(SettingPage::official, 0) == 0);
  }
  Person p{MenuApp({data, argv[1], "", {}, {}})};
  p.press(SETTINGS "dddauaua");           // the list of languages stands on the one chosen before
  CHECK(chosen() == installed[1].folder);
  p.press("bb");                 // back on the first page of the main menu, with "Settings" in focus
  p.wait(70);
  p.press("adddda");             // Options
  CHECK(p.app.depth() == 2);
  p.press("adda");               // Personal Preset Settings: the page of the fifth user, two rows down in two columns
  CHECK(p.app.depth() == 5);
  p.press("ddrb");               // another "Cursor Change"
  p.press("yab");                // his presets are the ones in use, said with OK; and out, which writes
  p.wait(70);
  CHECK(p.app.depth() == 2);
  {
    const auto s = pes::platform::read_profile(files).settings;
    CHECK(s.preset == 4 && s.presets[4].rows != menu::first_preset().rows && s.presets[1].rows == menu::first_preset().rows);
  }
  p.press("dadab");              // Soundtrack: the second song without its tick
  p.wait(70);
  CHECK(p.app.depth() == 2 && pes::platform::read_profile(files).settings.silent[0].size() == 1);
  p.press("daddub");             // VS COM Record
  p.press("da");                 // Credits
  p.wait(400);
  p.press("b");
  CHECK(p.app.depth() == 2);
  p.press("ddab");               // Data Version
  p.press("daa");                // Save System Data: no
  CHECK(p.app.depth() == 2);
  p.press("ara");                // yes
  p.wait(70);
  CHECK(p.app.depth() == 2 && p.app.title() == "PES 2021");
  p.press("b");
  CHECK(p.app.depth() == 1);
  p.press("adddda");
  p.press("dddda");              // Help: back to the main menu, with its picture in focus and no list
  CHECK(p.app.depth() == 1 && p.runs && p.app.title() == "PES 2021");
  p.press("a");
  p.press("ddddda");              // the list of the settings is open; Quit Game is its last row
  CHECK(p.app.depth() == 2 && p.runs);
  p.press("a");                     // No
  CHECK(p.app.depth() == 1 && p.runs);
  p.press("ara");                   // the question again, and yes
  CHECK(!p.runs);
  starts(data, std::string(argv[1]) + "_first");
  std::printf("settings by buttons: %d failures\n", fails);
  return fails != 0;
} catch (const std::exception& e) {
  std::printf("menu_settings_test: %s\n", e.what());
  return 1;
}
