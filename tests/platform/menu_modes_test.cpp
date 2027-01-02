// The modes League and Cup by buttons, from the main menu to their ends, with the stand-in for the matches: a cup of four teams with a match for the third
// place, and a season of a KONAMI League of three with the one after it. Each is saved, loaded again, and refused when its file is damaged or of the other mode.
//   menu_modes_test <folder for saves, emptied first>      needs PES_DATA; 77 without it
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <iterator>

#include "button_player.h"
#include "ml/competition_day.h"
#include "ml/career_view.h"
#include "ml/competition_mode.h"
#include "ml/competition_view.h"
#include "ml/date.h"
#include "ml/played_match.h"
#include "ml/world_state.h"

using namespace pes::ml;
namespace fs = std::filesystem;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {
using enum Key;
using Kind = World::Mode::Kind;
constexpr int kResults = 21;                 // a kind of music
constexpr size_t kTip = 300, kFile = 400;   // pictures until the page with a tip, or the windows over a list of saves, have gone

struct Visitor : ButtonPlayer {
  Kind kind;
  Visitor(const char* data, const std::string& saves, Kind k, uint32_t seed = 9) : ButtonPlayer{MenuApp({data, saves, "eng", {}, seed, {}, {}}), std::ofstream()}, kind(k) {}
  const World& world() const { return career().world; }
  bool stands() const { return app.career() && app.career()->open && world().mode.kind == kind && app.depth() == kCareer; }
  // "Kick Off", then the mode: its three ways to begin.
  void entry() { press({take}), wait(60), press(down, kind == Kind::league ? 5 : 6), press({take}), wait(60); }
  void start(size_t competition, std::initializer_list<Key> rules) {
    entry(), press({take}), wait(60);          // "New", the only one without a save; a window over the list
    press({take}), wait(60), press(down, competition), press({take}), wait(60);
    press(rules), press({take}), wait(60);
    for (int n = 0; !stands(); ++n) {          // settings, team, participants or draw: each as it is offered
      if (n > 20) throw std::runtime_error("the mode does not begin: " + std::to_string(app.depth()) + " pages");
      press({take}), wait(kTip);
    }
  }
  // The next match, or whatever stands over the menu, as it is offered.
  void on() { press({take}), wait(kTip), results = results || app.music() == kResults; }
  bool results = false;                        // their music was heard
  void to_menu() {
    for (int n = 0; !stands(); ++n) {
      if (n > 40) throw std::runtime_error("a page cannot be left: " + std::to_string(app.depth()) + " pages");
      on();
    }
  }
  // System > Save, on the first place; `tabs`: how far "System" is below the one in focus.
  void save(size_t tabs) {
    press(down, tabs), press({take}), wait(30), press({take}), wait(60), press({take}), wait(kFile);
    for (int n = 0; app.depth() > kCareer && n < 5; ++n) press({back}), wait(60);
    CHECK(app.depth() == kCareer);
    press({back}), press(up, tabs);
  }
};

// Everything a save keeps. Not the generator: as in a career, each start of the program draws from a new one.
std::string state(const Visitor& v) { return std::to_string(session_fingerprint(v.world(), {}, {})) + " " + std::to_string(v.world().date) + " " + std::to_string(v.world().matches.size()); }

// The save in the mode's own place: "Continue" goes on with it; another mode's file and a damaged one are refused, and the program goes on.
void saves_of(const char* data, const std::string& saves, const Visitor& before, const std::string& prefix, const std::string& other) {
  fs::path file;
  size_t files = 0;
  for (const auto& e : fs::directory_iterator(saves)) if (e.path().filename().string().starts_with(prefix)) file = e.path(), ++files;
  CHECK(files == 1);
  if (!files) return;
  {
    Visitor v(data, saves, before.kind);
    v.entry(), v.press({take}), v.wait(kFile);
    std::printf("continued: %zu pages, %s; saved: %s\n", v.app.depth(), v.stands() ? state(v).c_str() : "-", state(before).c_str());
    if (v.stands()) {
      const auto a = world_state::snapshot(before.world(), {}), b = world_state::snapshot(v.world(), {});
      for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) if (a[i] != b[i]) std::printf("  another after loading: %s\n", a[i].first.c_str());
    }
    CHECK(v.stands() && state(v) == state(before));
  }
  std::string bytes;
  { std::ifstream in(file, std::ios::binary); bytes.assign(std::istreambuf_iterator<char>(in), {}); }
  const auto refused = [&](const std::string& what, Kind kind, const fs::path& at, const std::string& content) {
    fs::create_directories(at.parent_path());
    { std::ofstream(at, std::ios::binary) << content; }
    Visitor v(data, at.parent_path().string(), kind);
    std::string fault;
    try { v.entry(), v.press(down, 2), v.press({take}), v.wait(60), v.press({take}), v.wait(kFile); } catch (const std::runtime_error& e) { fault = e.what(); }
    std::printf("%s: %s, %zu pages\n", what.c_str(), fault.empty() ? "its place cannot be taken" : fault.c_str(), v.app.depth());
    CHECK(!v.stands());
    CHECK(!v.app.draw(v.now).empty());
    fs::remove_all(at.parent_path());
  };
  std::string damaged = bytes;
  damaged[damaged.size() / 2] ^= 0x40;
  const fs::path apart = fs::path(saves) / "apart";
  refused("damaged", before.kind, apart / file.filename(), damaged);
  refused("cut off", before.kind, apart / file.filename(), bytes.substr(0, bytes.size() / 3));
  refused("of the other mode", before.kind == Kind::league ? Kind::cup : Kind::league, apart / (other + file.filename().string().substr(prefix.size())), bytes);
}
}  // namespace

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return 77;
  if (argc != 2) return 2;
  const std::string saves = argv[1];
  fs::remove_all(saves), fs::create_directories(saves);
  {
    Visitor v(data, saves, Kind::cup);
    v.start(12, {down, down, down, right, up, up, right, right, right, down, down, down, down, right, down});   // the KONAMI Cup: knockout, 4 teams, a match for the third place
    std::printf("KONAMI Cup: %d teams, third place %d, %zu matches\n", int(v.world().mode.teams), int(v.world().mode.third_place), v.world().matches.size());
    CHECK(v.world().mode.teams == 4 && v.world().mode.third_place == 1 && v.world().matches.size() == 4);
    for (int n = 0; !cup_over(v.world()) && n < 40; ++n) v.on();
    v.to_menu();
    CHECK(cup_over(v.world()) && v.world().matches.size() == 4);
    CHECK(v.results && v.app.music() == v.app.career()->music_of(view::game_competition(v.world())));   // the menu asks for its own again
    const uint32_t end = v.world().date;
    v.save(2);                                 // from "Game Plan": nothing comes next in a cup that is over
    CHECK(v.world().date == end);
    saves_of(data, saves, v, kCupFiles, kLeagueFiles);
  }
  {
    Visitor v(data, saves, Kind::league);
    Visitor* const p = &v;
    v.entry(), v.press({take}), v.wait(60), v.press({take}), v.wait(60), v.press(down, 40), v.press({take}), v.wait(60);   // the KONAMI League is the last
    v.press({down}), v.press(left, 15), v.press({up, take}), v.wait(60);
    for (int n = 0; !p->stands() && n < 20; ++n) v.on();
    CHECK(v.stands() && v.world().mode.teams == 3);
    for (int n = 0; !regulation_complete(v.world(), kKonamiLeagueTable) && n < 80; ++n) v.on();
    v.to_menu();
    CHECK(date_year(v.world().date) == 2021 && date_month(v.world().date) == 6 && date_day(v.world().date) == 30);   // as in the original (lab, 2 January 2027)
    v.save(4);
    saves_of(data, saves, v, kLeagueFiles, kCupFiles);
    v.on(), v.to_menu();                       // "Go to Next Season"; of three teams one does not play on the first matchday
    CHECK(date_year(v.world().date) == 2021 && date_month(v.world().date) == 8 && !regulation_complete(v.world(), kKonamiLeagueTable));
  }
  {
    // The AFC Champions League, until a club comes to its first quarter-final: what was drawn is shown before the menu, with the cup's music.
    constexpr int kAsianMusic = 8;
    const auto ahead = [](const Visitor& v) { return !cup_over(v.world()) && match_of_today(v.world()); };
    bool shown = false;
    const std::string fresh = saves + "/asia";   // without a save "New" is the first
    fs::create_directories(fresh);
    for (uint32_t seed = 0; seed < 40 && !shown; ++seed) {
      Visitor v(data, fresh, Kind::cup, seed);
      v.entry(), v.press({take}), v.wait(60), v.press({take}), v.wait(60), v.press(down, 4), v.press({take}), v.wait(60);
      for (int n = 0; !v.stands() && n < 20; ++n) v.on();
      CHECK(v.stands() && v.world().mode.competition == kAsianMusic && v.app.music() == kAsianMusic);
      while (v.stands() && ahead(v) && !view::drawn_today(v.world())) {
        const uint32_t day = v.world().date;
        v.results = false;
        for (int n = 0; v.world().date == day && !cup_over(v.world()) && n < 20; ++n) v.on();
        if (view::drawn_today(v.world())) {    // the results, then the draw, then the menu
          for (int n = 0; (!v.results || v.app.music() == kResults) && n < 8; ++n) v.on();
          shown = !v.stands() && v.app.music() == kAsianMusic;
          v.on();
          CHECK(shown && v.stands() && v.app.music() == kAsianMusic);
          std::printf("AFC Champions League: first quarter-final with seed %u\n", seed);
          break;
        }
        v.to_menu();
      }
    }
    CHECK(shown);
  }
  {
    // Two people in the English League, whose teams do not meet on the first matchday: the second one's menu follows at once, and the results after his match.
    Visitor v(data, saves, Kind::league);
    v.entry(), v.press(down, 1), v.press({take}), v.wait(60), v.press({take}), v.wait(60), v.press(down, 2), v.press({take}), v.wait(60);
    v.press({down, right, up, take}), v.wait(60);
    for (int n = 0; n < 6; ++n) v.press({take}), v.wait(60);   // the window; preset and team of the first; preset of the second, and the wheel on the first one's team
    v.press({down}), v.wait(60), v.press({take}), v.wait(60), v.on();
    CHECK(v.stands() && v.world().mode.people.size() == 2);
    const uint32_t day = v.world().date, second = v.world().mode.people[1];
    const auto* const today = match_of_today(v.world());
    CHECK(today);
    const int league = today ? today->reg : 0;
    const auto played = [&] { return std::count_if(v.world().matches.begin(), v.world().matches.end(), [&](const Match& m) { return m.date == day && m.reg == league && m.played; }); };
    for (int n = 0; !played() && n < 20; ++n) v.on();
    v.on();                                    // "Next" below "Full Time"
    CHECK(v.stands() && v.world().date == day && played() == 1 && v.world().manager_club == second);
    for (int n = 0; played() == 1 && n < 20; ++n) v.on();
    v.on();
    std::printf("after the second one's match: %zu pages, menu %d, %u then %u, %d played\n", v.app.depth(), v.stands(), day, v.world().date, int(played()));
    CHECK(!v.stands() && v.world().date != day && played() == 10);
    v.to_menu();
  }
  fs::remove_all(saves);
  std::printf("%s\n", fails ? "FAILED" : "ok");
  return fails ? 1 : 0;
} catch (const std::exception& e) {
  std::printf("menu_modes: %s\n", e.what());
  return 1;
}
