// Data test of the unfinished match in the menus' window (env PES_DATA; 77 if unset; argument: an empty folder for the saves). A match setup as Local Match
// makes it, of two clubs, one with a kit of its own and one with a painted kit: the page shows those clubs' players, lets the match run, tells that it is unfinished, and goes away on "return" without a result.
// With a third argument it opens the window for so many pictures and writes the last one there: ... <folder> <pictures> <bmp>
#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include "career_session.h"
#include "match_demonstration.h"
#include "match_scene.h"
#include "ml/career_view.h"
#include "ml/match_exchange.h"
#include "pc/construct_world.h"

using namespace pes;
using namespace pes::platform;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Below : Page {   // the page the match is opened from
  void act(const MenuInput&, uint32_t) override {}
  ui::DrawList draw(uint32_t, bool) const override { return {}; }
};

int main(int argc, char** argv) try {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) return std::puts("skipped: PES_DATA is not set"), 77;
  if (argc < 2) return 2;
  CareerSession session(data, argv[1], "eng");
  ml::World& world = session.career.world = world_of_matches(session.vfs, session.exe);
  const char* const home = argc > 4 ? argv[4] : "ARSENAL";
  const char* const away = argc > 5 ? argv[5] : "#102";
  const auto team = [&](const std::string& name) {
    for (const ml::Team& t : world.teams)   // "#102": by its number in Team.bin
      if (session.names.team(t.handle) == name || "#" + std::to_string(ml::view::team_view(world, t.handle).id) == name) return std::printf("%s: %s\n", name.c_str(), session.names.team(t.handle).c_str()), t.handle;
    throw std::runtime_error("no team " + name);
  };
  auto setup = std::make_shared<match::Setup>(ml::friendly_setup(world, session.tables.development, team(home), team(away), 7));
  setup->stadium = 2;

  const Lineup lineup = lineup_of(*setup, [](size_t, const match::SetupPlayer& p) { return Lineup::Man{p.id, 1, ""}; });
  for (size_t side = 0; side < 2; ++side) {
    CHECK(lineup.sides[side].team == setup->sides[side].id);
    for (size_t place = 0; place < lineup.sides[side].men.size(); ++place)
      CHECK(lineup.sides[side].men[place].id == setup->sides[side].squad.at(size_t(setup->sides[side].places[place])).id);
  }

  ui::Library lib([&](const std::string& path) { return session.vfs.read(path); }, "eng");
  for (const char* shared : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) lib.open("common/menu/system/" + std::string(shared) + ".bin");
  Pages pages(lib);
  pages.open(std::make_shared<Below>());
  open_demonstration(pages, session, "", setup, 0);
  if (!pages.notice().empty()) std::printf("%s\n", pages.notice().c_str());
  CHECK(pages.depth() == 2);
  if (argc > 3) {
    MenuWindow w;
    w.frames = std::atol(argv[2]), w.snapshot = argv[3];
    w.act = [&](const MenuInput& in, uint32_t now) { pages.act(in, now); return pages.depth() > 1; };
    w.draw = [&](uint32_t now) { return pages.draw(now); };
    w.stage = [&] { return pages.stage(); };
    return run_menu_window(w);
  }
  CHECK(pages.stage() != nullptr);
  const scene::Camera before = pages.stage() ? pages.stage()->camera : scene::Camera{};
  for (uint32_t now = 1; now <= 600; ++now) pages.act({}, now);
  CHECK(pages.stage() && !pages.stage()->instances.empty());
  CHECK(pages.stage() && (pages.stage()->camera.eye.x != before.eye.x || pages.stage()->camera.target.x != before.target.x));   // the match goes on
  CHECK(!pages.draw(600).empty());
  MenuInput back;
  back.back = true;
  pages.act(back, 601);
  for (uint32_t now = 602; now < 700; ++now) pages.act({}, now);
  CHECK(pages.depth() == 1 && pages.stage() == nullptr);
  if (!failures) std::puts("the match in the menus' window: as it should be");
  return failures != 0;
} catch (const std::exception& e) {
  std::printf("FAIL: %s\n", e.what());
  return 1;
}
