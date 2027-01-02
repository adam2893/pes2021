#include "menu_cli.h"

#include <cstdio>
#include <ctime>
#include <exception>

#include "menu_window.h"
#include "mods_report.h"

namespace pes::platform {

int run_menu(const MenuProgram& p) try {
  MenuApp::Options o{.data_dir = p.data_dir, .saves_dir = p.saves_dir, .language = p.language, .background = {}, .chance = {}, .mods_dir = p.mods_dir,
                     .tell_of_mod_file = [&](const std::string& s) { tell_of_mod_file(s, p.mods_dir); }, .show_match = p.show_match};
  // The original draws lots for what is behind the menu; a check gets the same every time.
  if (p.frames < 0) {
    o.background = {.footballer = int(std::time(nullptr) % screens::Background{}.footballers()), .colours = int(std::time(nullptr) / 4 % 2)};
    o.title = true;
  }
  MenuApp app(o);
  tell_mods(app.mods(), p.mods_dir);
  MenuWindow w;
  w.frames = p.frames;
  w.snapshot = p.snapshot;
  w.draw = [&](uint32_t now) { return app.draw(now); };
  w.stage = [&] { return app.stage(); };
  w.title = [&] { return app.title(); };
  w.types = [&] { return app.types(); };
  w.act = [&](const MenuInput& in, uint32_t now) { return app.act(in, now); };
  return run_menu_window(w);
} catch (const std::exception& e) {
  std::fprintf(stderr, "menu: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
