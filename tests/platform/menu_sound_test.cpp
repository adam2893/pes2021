// The sound of the menus from the installed game: every name the program has for a sound is a cue that can be played, the music changes over as it should,
// the volumes and the ticks of the soundtrack do something, and the pages ask for the sounds of their buttons.
//   menu_sound_test <empty folder>      needs PES_DATA; 77 without it
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "button_player.h"
#include "menu_sound.h"

namespace {

using namespace pes;
using platform::MenuSound;
int faults = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++faults; } } while (0)

std::vector<float> heard(audio::Mixer& m, size_t ms, size_t block = 480) {
  std::vector<float> out(2 * (ms * audio::Mixer::kRate / 1000));
  for (size_t at = 0; at < out.size() / 2; at += block) m.render(out.data() + 2 * at, std::min(block, out.size() / 2 - at));
  return out;
}
float loudest(const std::vector<float>& s) {
  float most = 0;
  for (const float x : s) most = std::max(most, std::abs(x));
  return most;
}

// A player whose pictures and samples go on together.
struct Listener {
  MenuSound sound;
  uint32_t now = 0;
  Listener(const vfs::Vfs& files, const platform::SoundTables& tables, uint32_t seed = 5) : sound(files, tables, seed) {}
  float pictures(size_t n, int music, std::vector<int> asked = {}) {
    float most = 0;
    while (n--) {
      sound.step(asked, music, now++);
      asked.clear();
      std::vector<float> block(2 * 800);
      sound.mixer().render(block.data(), 800);   // a picture is 1/60 s
      most = std::max(most, loudest(block));
    }
    return most;
  }
};

void banks(const vfs::Vfs& files, const platform::SoundTables& tables) {
  CHECK(tables.cues.size() == 172 && tables.music.size() == 37 && tables.cues[5] == "SE_SYS_CURSOR" && tables.cues[20] == "SE_DECIDE_KICKOFF");
  Listener l(files, tables);
  for (const std::string& f : l.sound.failed()) std::printf("%s\n", f.c_str()), ++faults;
  std::set<std::string> missing;
  size_t waves = 0;
  const auto look = [&](const std::string& cue) {
    const auto s = l.sound.find(cue);
    if (!s) { missing.insert(cue); return; }
    for (const auto& w : s->waves) { (void)hca::Wave(w); ++waves; }
  };
  for (const std::string& c : tables.cues) look(c);
  for (const auto& m : tables.music) if (m.way == audio::MusicKind::Way::cue) look(m.cue);
  for (const auto& s : l.sound.songs().songs) look(s.cue);
  // A name in two banks: the data pack's is taken.
  for (const auto& [cue, pack, other] : {std::array{"SE_SYS_ERROR", "DP", "SE_System"}, std::array{"SE_OL_MATCHING_NG", "DP_Mode", "SE_Mode"}, std::array{"SE_SYS_DECIDE_02", "SE_Mode", "SE_System"}}) {
    const auto size = [&, cue = cue](const char* name) {
      const acb::Bank b = acb::parse_bank(files.read(std::string("common/sound/menu/acb/") + name + ".acb"));
      const acb::Cue* c = b.cue(cue);
      if (!c || c->voices.empty() || b.waves[c->voices[0].wave].streamed) return uint64_t(0);
      return acb::parse_wave_list(b.own.data(), b.own.size(), b.own.size()).waves.at(b.waves[c->voices[0].wave].number).size;
    };
    const auto s = l.sound.find(cue);
    CHECK(s && size(pack) && size(other) && size(pack) != size(other) && s->waves[0]->size() == size(pack));
  }
  std::printf("%zu waves of the named cues, %zu cues are not in the menus' banks:", waves, missing.size());
  for (const auto& m : missing) std::printf(" %s", m.c_str());
  std::printf("\n");
}

void levels(const vfs::Vfs& files, const platform::SoundTables& tables) {
  // The same calls give the same samples.
  Listener a(files, tables), b(files, tables);
  a.sound.mixer().start(*a.sound.find("SE_SYS_DECIDE")), b.sound.mixer().start(*b.sound.find("SE_SYS_DECIDE"));
  const auto once = heard(a.sound.mixer(), 500);
  CHECK(once == heard(b.sound.mixer(), 500) && loudest(once) > 0.01f);
  // A volume of 0 is silence, half of it half as loud; the other category does not care.
  menu::SystemSettings s;
  const auto at = [&](uint8_t effects, uint8_t music) {
    s.set(menu::SettingPage::audio, size_t(menu::Volume::menu_effects), effects), s.set(menu::SettingPage::audio, size_t(menu::Volume::music), music);
    Listener l(files, tables);
    l.sound.follow(s);
    l.sound.mixer().start(*l.sound.find("SE_SYS_DECIDE"));
    return loudest(heard(l.sound.mixer(), 500));
  };
  const float full = at(15, 0);
  CHECK(at(0, 15) == 0 && full > 0.01f && std::abs(at(5, 15) / full - 1.0f / 3) < 0.01f);
}

void changes(const vfs::Vfs& files, const platform::SoundTables& tables) {
  Listener l(files, tables);
  menu::SystemSettings s;
  l.sound.follow(s);
  CHECK(l.pictures(60, 36) == 0 && !l.sound.song());                 // silence
  CHECK(l.pictures(180, 32) == 0);                                   // the title's music: its cue leads to one that no bank of the game has (docs/formats/acb.md)
  l.pictures(300, 36);
  CHECK(l.pictures(180, 21) > 0.005f && !l.sound.song());            // the music of the results, which is no song of the list
  l.pictures(60, 0);
  CHECK(!l.sound.song());                                            // from a cue to the list: two seconds
  CHECK(l.pictures(180, 0) > 0.005f && l.sound.song());
  const auto* before = l.sound.song();
  l.pictures(60, 0);
  CHECK(l.sound.song() == before);                                   // the same kind asked for again changes nothing
  // Without its tick it plays to its end, but a list with one song only plays that one.
  const auto* list = l.sound.songs().list("Menu");
  CHECK(list && list->ids.size() > 2);
  for (size_t i = 0; i + 1 < list->ids.size(); ++i) s.silent[0].insert(list->ids[i]);
  l.sound.follow(s);
  l.pictures(300, 36);
  l.pictures(120, 0);
  CHECK(l.sound.song() && l.sound.song()->id == list->ids.back());
  s.silent[0].insert(list->ids.back());
  l.sound.follow(s);
  l.pictures(300, 36);
  CHECK(l.pictures(120, 0) == 0 && !l.sound.song());                 // no song at all
}

void pages(const std::string& data, const std::string& saves) {
  platform::MenuApp::Options o{data, saves, "eng", {}, {}};
  o.sound = 7;
  ButtonPlayer p{MenuApp(o), std::ofstream()};
  const auto after = [&](std::initializer_list<Key> keys) { p.press(keys); return p.app.asked_sounds(); };
  using Asked = std::vector<int>;
  if (!p.app.sound()) throw std::runtime_error("the program has no sound");
  CHECK(p.app.music() == 0);
  p.press(Key::right, 2);
  CHECK(after({Key::right}) == Asked{24});
  CHECK(after({Key::take}) == Asked{21});       // the settings
  CHECK(after({Key::down}) == Asked{25});
  CHECK(after({Key::back}) == Asked{23});
  CHECK(after({Key::back}) == Asked{});         // nothing to go back to

  // The page of the songs: silence, until one is played by itself.
  const auto second = [&] {
    float most = 0;
    for (int i = 0; i < 60; ++i) {
      p.app.act({}, p.now++);
      std::vector<float> block(2 * 800);
      p.app.sound()->mixer().render(block.data(), 800);
      most = std::max(most, loudest(block));
    }
    return most;
  };
  p.press({Key::take}), p.press(Key::down, 4), p.press({Key::take, Key::down, Key::take});
  CHECK(p.app.music() == 36);
  for (int i = 0; i < 5; ++i) second();
  CHECK(second() == 0);
  p.press({Key::down, Key::menu});
  second(), second();
  CHECK(second() > 0.005f && p.app.music() == 36);
  p.press({Key::menu});
  second();
  CHECK(second() == 0);
  p.press({Key::menu, Key::back});
  CHECK(p.app.music() == 0);
  for (int i = 0; i < 3; ++i) second();
  CHECK(p.app.sound()->song());                 // the music of the menus is back
}

}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data) return 77;
  if (argc != 2) return 2;
  std::filesystem::create_directories(argv[1]);
  vfs::Vfs files;
  files.mount_game(data);
  const auto tables = platform::read_sound_tables(std::string(data) + "/../PES2021.exe");
  banks(files, tables);
  levels(files, tables);
  changes(files, tables);
  pages(data, argv[1]);
  std::printf(faults ? "menu sound: %d faults\n" : "menu sound: ok\n", faults);
  return faults ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("menu_sound: %s\n", e.what());
  return 1;
}
