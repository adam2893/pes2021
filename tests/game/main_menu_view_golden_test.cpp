// A walk through the original's main menu, built from the player's files (PES_DATA): every picture on the way is complete, and after a
// movement has ended the screen is the same as one that was opened in that state. How it looks at rest is compared with captures in ui_screens_golden.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <string>

#include "screens/main_menu_view.h"
#include "vfs/vfs.h"

using namespace pes;
using ui::Direction;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

// `strength`: also how strong each piece is, which follows the round of the glow.
static bool same_window(const ui::DrawList& a, const ui::DrawList& b, bool strength) {
  const auto window = [](const ui::DrawList& l) {   // the background moves by its own clock
    std::vector<const ui::Draw*> out;
    for (const ui::Draw& d : l) if (d.node.rfind("main/window", 0) == 0 && d.mul[3] > 0 && !d.vertices.empty()) out.push_back(&d);
    return out;
  };
  const auto x = window(a), y = window(b);
  const auto same = [&](const ui::Draw* p, const ui::Draw* q) {
    return p->node == q->node && p->image == q->image && (!strength || std::equal(p->mul, p->mul + 4, q->mul)) && p->vertices.size() == q->vertices.size() &&
           std::equal(p->vertices.begin(), p->vertices.end(), q->vertices.begin(), [](const ui::Vertex& v, const ui::Vertex& w) { return v.x == w.x && v.y == w.y && v.u == w.u && v.v == w.v; });
  };
  for (size_t i = 0; i < std::max(x.size(), y.size()); ++i)
    if (i >= x.size() || i >= y.size() || !same(x[i], y[i])) {
      std::printf("draw %zu of %zu / %zu: %s, opened there %s\n", i, x.size(), y.size(), i < x.size() ? x[i]->node.c_str() : "none", i < y.size() ? y[i]->node.c_str() : "none");
      return false;
    }
  return !x.empty();
}

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("main_menu_view_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  try {
    vfs::Vfs files;
    files.mount_game(data);
    ui::Library lib([&](const std::string& p) { return files.read(p); }, "use");
    for (const char* p : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) lib.open("common/menu/system/" + std::string(p) + ".bin");
    const auto available = [](const menu::MainChoice& c) { return c.kind != menu::MainChoice::Kind::mode_from || c.from != menu::MainChoice::From::automatic_save; };
    menu::MainMenu menu(available);
    screens::MainMenuView view(lib, menu, {}, 0);
    uint32_t now = 0;
    size_t least = 100000;
    std::set<std::string> wide;
    const auto run = [&](uint32_t pictures) {
      for (uint32_t i = 0; i < pictures; ++i, ++now) {
        ui::SceneReport r;
        const ui::DrawList d = view.draw(now, &r);
        least = std::min(least, d.size());
        if (!r.unresolved.empty()) { std::printf("picture %u: %s\n", now, r.unresolved.front().c_str()); ++failures; return; }
        CHECK(r.missing_letters == 0);
        wide.insert(r.too_wide.begin(), r.too_wide.end());
      }
    };
    const auto again = [&](const char* where, bool strength = true) {   // the same state, opened at the moment of the last movement
      const uint32_t moved = now;
      run(200);
      const screens::MainMenuView fresh(lib, menu, {}, moved);
      const bool same = same_window(view.draw(now), fresh.draw(now), strength);
      if (!same) std::printf("%s: not the same as opened there\n", where), ++failures;
    };
    const auto begun = std::chrono::steady_clock::now();
    run(120);
    const auto here = [&] { return menu.page().at(menu.focus()); };
    // Kick Off: ten choices in five places. Down to the last, up again, and the League page behind it.
    CHECK(!view.confirm(now) && menu.in_submenu() && menu.page().size() == 10 && menu.focus() == 0);
    for (size_t i = 1; i < 10; ++i) { run(7); CHECK(view.move({Direction::down, true}, now) && menu.focus() == i); }
    CHECK(!view.move({Direction::down, true}, now));
    again("the end of Kick Off", false);   // the highlight has stayed in the last place, and its glow runs on
    for (size_t i = 9; i > 5; --i) CHECK(view.move({Direction::up, false}, now) && menu.focus() == i - 1);   // the window still shows 5 to 9
    CHECK(view.move({Direction::up, true}, now) && menu.focus() == 4 && view.move({Direction::down, true}, now) && view.move({Direction::down, true}, now));
    const size_t league = menu.focus();
    CHECK(here()->kind == menu::MainChoice::Kind::submenu && !view.confirm(now) && menu.page().size() == 3 && menu.focus() == 1);
    again("the page of League");
    CHECK(view.back(now) && menu.focus() == league);
    again("back on Kick Off");
    CHECK(view.back(now) && !menu.in_submenu() && menu.focus() == 0);
    // To Master League, faster than the movements end.
    for (const Direction d : {Direction::right, Direction::down}) { CHECK(view.move({d, true}, now)); run(7); }
    CHECK(here()->text == 60948637);
    // The page that is left fades out under the one that comes (captures in the middle of both ways: 0.0315 and 0.142 of 1).
    const auto strongest = [&](const char* page, uint32_t later) {
      float most = 0;
      for (const ui::Draw& d : view.draw(now + later)) if (d.mask != ui::Mask::close && d.node.starts_with(std::string("main/window/dmm_main/") + page)) most = std::max(most, d.mul[3]);
      return most;
    };
    CHECK(!view.confirm(now) && menu.in_submenu() && menu.focus() == 1);   // "New": nothing to continue
    CHECK(std::abs(strongest("p_topMenu", 8) - 4 / 127.f) < 1e-3f && strongest("p_topMenu", 11) == 0);
    again("the page of Master League");
    CHECK(!view.move({Direction::up, true}, now));
    CHECK(view.move({Direction::down, true}, now) && menu.focus() == 2);
    again("Load");
    const menu::MainChoice* load = view.confirm(now);
    CHECK(load && load->mode == menu::kModeMasterLeague && load->from == menu::MainChoice::From::save);
    CHECK(view.back(now) && !menu.in_submenu() && here()->text == 60948637 && !view.back(now));
    CHECK(std::abs(strongest("p_subMenu", 7) - 18 / 127.f) < 1e-3f && strongest("p_subMenu", 11) == 0);
    again("back on the first page");
    // Below the menu: one page, reached from the lower row of the first page only; nothing can be done there but going up again.
    const size_t left = menu.focus();
    CHECK(view.move({Direction::down, true}, now) && view.is_below() && menu.focus() == left);
    CHECK(!view.move({Direction::up, true}, now) && !view.confirm(now) && !view.back(now));   // still moving
    run(60);
    for (const Direction d : {Direction::down, Direction::left, Direction::right}) CHECK(!view.move({d, true}, now));
    CHECK(!view.confirm(now) && !view.back(now) && view.is_below() && !menu.in_submenu());
    CHECK(view.move({Direction::up, true}, now) && !view.is_below() && menu.focus() == left);
    again("up from below", false);   // the focus never left its choice, and its glow runs on
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begun).count() / now;
    std::printf("%u pictures, at least %zu draws each, %.2f ms each to build\n", now, least, ms);
    for (const auto& w : wide) std::printf("wider than its place: %s\n", w.c_str());
    CHECK(least > 50);
  } catch (const std::exception& e) { std::printf("error: %s\n", e.what()); ++failures; }
  std::printf("main menu view golden: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
}
