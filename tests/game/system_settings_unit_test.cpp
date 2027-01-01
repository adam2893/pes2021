// The settings of the program: first values, limits, the lines of the file there and back, the sets of commands.
#include <cstdio>
#include <sstream>
#include <string>

#include "menu/main_menu.h"
#include "menu/system_settings.h"

using namespace pes::menu;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {

SystemSettings read(const std::string& lines) {
  SystemSettings s;
  std::istringstream in(lines);
  for (std::string line; std::getline(in, line);) CHECK(s.read_line(line));
  return s;
}

}  // namespace

int main() {
  SystemSettings s;
  // As the running original showed them with a fresh system file.
  CHECK(!s.started && s.theme == 0 && s.preset == 0 && s.get(SettingPage::game_speed, 0) == 2);
  CHECK(s.get(SettingPage::brightness, 0) == 50 && s.get(SettingPage::brightness, 1) == 50);
  for (size_t i = 0; i < 7; ++i) CHECK(s.get(SettingPage::audio, i) == info(SettingPage::audio).rows[i].most);
  CHECK(read(s.lines()).lines() == s.lines());
  for (size_t p = 0; p < size_t(SettingPage::kCount); ++p)   // every first value is one of its row
    for (const Setting& r : info(SettingPage(p)).rows) CHECK(r.first <= r.most && (r.choices.empty() || r.choices.size() == size_t(r.most) + 1));

  s.set(SettingPage::brightness, 1, 200);
  CHECK(s.get(SettingPage::brightness, 1) == 100);
  s.set(SettingPage::video, kGraphicsQuality, 2);   // High brings its rows with it, a changed row makes it Custom
  CHECK(s.get(SettingPage::video, 2) == 10 && s.get(SettingPage::video, 3) == 2 && s.choices(SettingPage::video, 0, false).size() == 3);
  s.set(SettingPage::video, 5, 0);
  CHECK(s.get(SettingPage::video, kGraphicsQuality) == kCustomQuality && s.choices(SettingPage::video, 0, true).size() == 4);

  s.started = s.theme_seen = true;
  s.theme = 5;
  s.preset = 31;
  s.silent[SystemSettings::in_menus] = {19000, 19007};
  s.presets[3].name = "A = B, C";
  s.presets[3].cross = true;
  s.presets[3].rows[size_t(PresetRow::shot)] = 2;
  begin_commands(s.presets[3], PadSet::alternate);
  s.presets[3].custom.exchange(false, PadButton::x, PadButton::left_shoulder);
  const SystemSettings again = read(s.lines());
  CHECK(again.lines() == s.lines() && again.theme == 5 && again.preset == 31 && again.presets[3].name == "A = B, C" && again.presets[3].cross);
  CHECK(again.presets[3].custom == s.presets[3].custom && again.silent[0].size() == 2 && again.silent[1].empty());

  // What is out of range or broken changes nothing.
  for (const char* line : {"theme=6", "theme=-1", "theme=", "theme=1x", "preset=32", "picture.contrast=101", "preset1.custom=1,2,3", "preset1.custom=1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1",
                           "preset33.name=x", "nothing", "", "=", "preset", "video.quality=9"}) {
    SystemSettings t;
    t.read_line(line);
    if (t.lines() != SystemSettings().lines()) std::printf("FAIL: \"%s\" changed something\n", line), ++fails;
  }

  // Each set holds every command once, whatever is exchanged; the kind "Alternate" also replaces the user's own set.
  const PadCommands own;
  for (const PadSet set : {PadSet::standard, PadSet::alternate}) CHECK(pad_set(set, own).valid());
  CHECK(!(pad_set(PadSet::standard, own) == pad_set(PadSet::alternate, own)));
  for (size_t a = 0; a < kPadButtons; ++a)
    for (size_t b = 0; b < kPadButtons; ++b)
      for (const bool defending : {false, true}) {
        PadCommands c = pad_set(PadSet::standard, own);
        c.exchange(defending, PadButton(a), PadButton(b));
        CHECK(c.valid());
        c.exchange(defending, PadButton(a), PadButton(b));
        CHECK(c == pad_set(PadSet::standard, own));
      }
  Preset p = first_preset();
  begin_commands(p, PadSet::alternate);
  CHECK(p.custom == pad_set(PadSet::alternate, own));
  begin_commands(p, PadSet::standard);
  CHECK(p.custom == pad_set(PadSet::alternate, own));

  size_t online = 0;
  for (const MainChoice& c : main_choices()) online += needs_server(c);
  CHECK(online == 13);
  std::printf("system settings: %d failures\n", fails);
  return fails != 0;
}
