#include "menu_cli.h"

#include <cstdio>
#include <ctime>
#include <exception>

#include "menu_window.h"
#include "screens/main_menu_view.h"
#include "vfs/vfs.h"

namespace pes::platform {

int run_menu(const MenuProgram& p) try {
  using menu::MainChoice;
  vfs::Vfs files;
  files.mount_game(p.data_dir);
  ui::Library library([&](const std::string& path) { return files.read(path); }, p.language);
  for (const char* shared : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) library.open("common/menu/system/" + std::string(shared) + ".bin");
  // No automatic save is looked for yet, so "Continue" cannot be taken (placeholder PH-6).
  menu::MainMenu menu([](const MainChoice& c) { return c.kind != MainChoice::Kind::mode_from || c.from != MainChoice::From::automatic_save; });
  // The original draws lots for what is behind the menu; a check gets the same every time.
  screens::MainMenuView::Background background;
  if (p.frames < 0) background = {int(std::time(nullptr) % screens::MainMenuView::kFootballers), int(std::time(nullptr) / 4 % 2)};
  screens::MainMenuView view(library, menu, background, 0);

  constexpr const char* kTitle = "PES 2021";
  std::string title = kTitle;
  MenuWindow w;
  w.frames = p.frames;
  w.snapshot = p.snapshot;
  w.draw = [&](uint32_t now) { return view.draw(now); };
  w.title = [&] { return title; };
  w.act = [&](const MenuInput& in, uint32_t now) {
    if (in.step || in.confirm || in.back) title = kTitle;
    if (in.step && view.move(*in.step, now)) return true;   // the original looks at the other buttons only when the focus stays
    if (in.back) view.back(now);
    if (!in.confirm) return true;
    const MainChoice* taken = view.confirm(now);
    if (!taken) return true;
    if (taken->kind == MainChoice::Kind::quit) return false;
    // Not a message of the original: it stands outside its picture, in the window's title (placeholder PH-6).
    title = std::string(kTitle) + " - \"" + std::string(library.text(taken->text).value_or("this choice")) + "\" is not available in this program yet";
    std::printf("%s\n", title.c_str());
    return true;
  };
  return run_menu_window(w);
} catch (const std::exception& e) {
  std::fprintf(stderr, "menu: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
