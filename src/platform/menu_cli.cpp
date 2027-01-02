#include "menu_cli.h"

#include <cstdio>
#include <ctime>
#include <exception>

#include "audio_output.h"
#include "menu_app.h"
#include "menu_window.h"
#include "mods_report.h"

namespace pes::platform {

int run_menu(const MenuProgram& p) try {
  MenuApp::Options o{.data_dir = p.data_dir, .saves_dir = p.saves_dir, .language = p.language, .background = {}, .chance = {}, .mods_dir = p.mods_dir,
                     .tell_of_mod_file = [&](const std::string& s) { tell_of_mod_file(s, p.mods_dir); }};
  // The original draws lots for what is behind the menu; a check gets the same every time.
  if (p.frames < 0) {
    o.background = {.footballer = int(std::time(nullptr) % screens::Background{}.footballers()), .colours = int(std::time(nullptr) / 4 % 2)};
    o.title = true;
    o.sound = uint32_t(std::time(nullptr));
  }
  MenuApp app(o);
  tell_mods(app.mods(), p.mods_dir);
  const auto loudspeaker = app.sound() ? open_audio_output([mixer = &app.sound()->mixer()](float* stereo, size_t samples) { mixer->render(stereo, samples); }) : nullptr;   // goes before the mixer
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
