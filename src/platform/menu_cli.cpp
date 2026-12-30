#include "menu_cli.h"

#include <cstdio>
#include <ctime>
#include <exception>

#include "menu_app.h"
#include "menu_window.h"

namespace pes::platform {

int run_menu(const MenuProgram& p) try {
  MenuApp::Options o{p.data_dir, p.saves_dir, p.language, {}, {}};
  // The original draws lots for what is behind the menu; a check gets the same every time.
  if (p.frames < 0) o.background = {int(std::time(nullptr) % screens::MainMenuView::kFootballers), int(std::time(nullptr) / 4 % 2)};
  MenuApp app(o);
  MenuWindow w;
  w.frames = p.frames;
  w.snapshot = p.snapshot;
  w.draw = [&](uint32_t now) { return app.draw(now); };
  w.title = [&] { return app.title(); };
  w.types = [&] { return app.types(); };
  w.act = [&](const MenuInput& in, uint32_t now) { return app.act(in, now); };
  return run_menu_window(w);
} catch (const std::exception& e) {
  std::fprintf(stderr, "menu: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
