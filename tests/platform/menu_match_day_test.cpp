// The manager's own matches by the buttons: "To Next Match" with the menu before the match, its "Stadium" and "Game Plan", the way back, kick-off, "Full
// Time" and the round's pages; the same with the coach's entry. What is written is what would be typed: the matches have the results they have there.
//   menu_match_day_test <saves folder with a new career in slot 1> <commands file> <not used>      needs PES_DATA; 77 without it
#include <cstdlib>

#include "button_player.h"
#include "file_storage.h"
#include "ml/career_view.h"
#include "ml/played_match.h"
#include "ml/match_weather.h"
#include "profile.h"

using namespace pes::ml;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {
using enum Key;
constexpr size_t kMenu = kCareer + 1, kTip = 200;   // the menu before the match; pictures until the page with a tip has gone

struct Person : ButtonPlayer {
  const World& world() const { return career().world; }
  uint64_t print() const { return session_fingerprint(world(), career().rng, career().alt); }
  void next() {
    if (world().deadline_hours) press({take, down, take, right, take});   // past the hours of the last day of transfers
    else press({take, take});
    typed << "next\n";
    go_through();
  }
  void to_a_match() {
    for (int n = 0; !view::calendar_view(world()).match; ++n) {
      if (n > 60) throw std::runtime_error("no match comes");
      next();
    }
  }
  void leave_page(size_t depth) {
    for (int n = 0; app.depth() > depth; ++n) {
      if (n > 9) throw std::runtime_error("a page cannot be left");
      press({back});
    }
  }
  // Two of the eleven change places: what would be typed for it.
  std::string exchange() {
    const auto before = world().user_team()->slots;
    press({right, take});
    CHECK(app.depth() == kMenu + 1);
    press({take, up, take, right, take});
    leave_page(kMenu);
    press({left});
    std::string out = "plan swap";
    for (size_t s = 0; s < before.size(); ++s) if (world().user_team()->slots[s] != before[s]) out += " " + std::to_string(s + 1);
    return out;
  }
  // The news at the top of the career's menu, turned by hand: the focus goes down to the panels and right to the news.
  void turn_news() {
    const auto letters = [&] { size_t n = 0; for (const auto& d : app.draw(now)) n += d.vertices.size(); return n; };
    const auto flick = [&](int to) { MenuInput in; in.flick = to; if (!app.act(in, now)) throw std::runtime_error("the program has ended"); now += 90; app.act({}, now); };
    CHECK(world().news.size() > 1);
    press({down, right});
    flick(1);
    const size_t one = letters();
    flick(-1);
    CHECK(letters() != one);
    flick(1);
    CHECK(letters() == one);
    press({left, up});
  }
  void kick_off() {
    const uint32_t today = world().date;
    press({take});
    CHECK(world().date == today && app.title().find("stand-in") == std::string::npos);   // a tip first
    wait(kTip);
    CHECK(app.depth() == kCareer + 1 && world().date != today && app.title().find("stand-in") != std::string::npos);
    typed << "next\n";
    press({help, take, help});        // the picture without the page, and back
    CHECK(app.depth() == kCareer + 1);
    press({take});                    // Next
    CHECK(app.title().find("stand-in") == std::string::npos);
    go_through();
  }
};

}  // namespace

static int play(char** argv) {
  {
    pes::platform::FileStorage files(argv[1]);
    pes::platform::Profile profile = pes::platform::read_profile(files);
    profile.plan_seen = 15;   // the game plan's explanations
    pes::platform::write_profile(files, profile);
  }
  Person p{{MenuApp({std::getenv("PES_DATA"), argv[1], "use", {}, 7}), std::ofstream(argv[2])}};
  p.typed << "chance 7\nload 1\n";
  p.press({down, right, take, down, down, take, take});   // Master League, Load, the first place
  p.wait(p.kLoading);
  p.go_through();

  p.to_a_match();
  const uint64_t before = p.print();
  p.press({take, take});                 // To Next Match
  CHECK(p.app.depth() == kMenu);
  CHECK(p.exchange() != "plan swap");
  CHECK(p.print() != before);
  p.press({left, take});                 // Stadium: what the match leaves open
  CHECK(p.app.depth() == kMenu + 1);
  p.press({down, right, down, right, down, right, back});
  p.press({right, right, right, take});  // "General Settings": a career has them elsewhere, the button does nothing
  CHECK(p.app.depth() == kMenu);
  p.press({right, take});                // Camera Settings
  CHECK(p.app.depth() == kMenu + 1);
  p.leave_page(kMenu);
  p.press({back, take});                 // leave? No
  CHECK(p.app.depth() == kMenu);
  p.press({back, right, take});          // Yes: the plan is the one from before
  CHECK(p.app.depth() == kCareer);
  CHECK(p.print() == before);

  p.press({take, down, down, take});     // the sides: the manager stays on his team's, as a coach or not
  CHECK(p.app.depth() == kMenu);
  p.press({left, right, messages, back});
  CHECK(p.app.depth() == kCareer);
  p.press({take, take});
  CHECK(p.app.depth() == kMenu);
  p.kick_off();

  p.to_a_match();
  p.turn_news();
  p.press({take, down, take});           // as a coach
  CHECK(p.app.depth() == kMenu);
  p.typed << p.exchange() << '\n';
  p.kick_off();
  p.typed.close();                       // what follows has no command: the grass of his own ground

  int homes = 0;
  for (int n = 0; n < 12 && !homes; ++n) {
    p.to_a_match();
    const Match m = *pes::ml::match_of_today(p.world());
    const World::OwnGround was = p.world().own_ground;
    CHECK(was.grass == 1 && was.pitch == 1);
    p.press({take, take, left, take, down, down, down, right, back, right});
    CHECK(p.app.depth() == kMenu);
    homes += on_own_ground(p.world(), m);
    p.kick_off();
    CHECK((p.world().own_ground.grass != was.grass) == (homes > 0));
  }
  CHECK(homes == 1);
  std::printf("match days by buttons: %d failures\n", fails);
  return fails != 0;
}

int main(int argc, char** argv) {
  if (!std::getenv("PES_DATA")) return 77;
  if (argc != 4) return 1;
  try { return play(argv); }
  catch (const std::exception& e) { std::printf("menu_match_day_test: %s\n", e.what()); return 1; }
}
