// Moving through the original's menus on their real places (PES_DATA): every step from every choice. The steps marked below were made in the running
// original on 29 December 2026. The size of the screen, which the original uses to go round, was not read: it must not matter.
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "ui/focus.h"
#include "vfs/vfs.h"

using namespace pes::ui;

static bool all_reached(const std::vector<Box>& b) {
  for (size_t from = 0; from < b.size(); ++from) {
    std::vector<size_t> open{from};
    std::vector<bool> seen(b.size());
    seen[from] = true;
    while (!open.empty()) {
      const size_t at = open.back();
      open.pop_back();
      for (int d = 0; d < 4; ++d)
        if (const auto to = next_choice(b, at, {Direction(d), true}, false); to && !seen[*to]) seen[*to] = true, open.push_back(*to);
    }
    for (bool s : seen) if (!s) return false;
  }
  return true;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("ui_focus_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  bool ok = true;
  try {
    pes::vfs::Vfs files;
    files.mount_game(data);
    Library lib([&](const std::string& p) { return files.read(p); }, "use");
    for (const char* p : {"topModeSelectDMM", "topModeSelectDMMBg", "modeStartType"}) lib.open("common/menu/general/" + std::string(p) + ".bin");
    const auto page = [&](const char* movie, const std::vector<std::pair<std::string, std::string>>& labels, const std::string& choice, int n, bool round, const std::string& expected) {
      Scene s(lib, movie);
      for (const auto& [part, label] : labels) s.part(part).label = label;
      const auto boxes = s.boxes(1000);
      std::vector<Box> b;
      for (int i = 0; i < n; ++i) {
        const auto it = boxes.find(choice + std::to_string(i));
        if (it == boxes.end()) throw std::runtime_error("no " + choice + std::to_string(i));
        b.push_back(it->second);
      }
      std::string got;   // per choice: up, down, left, right; a point = stays
      for (size_t i = 0; i < b.size(); ++i) {
        for (int d = 0; d < 4; ++d) {
          const auto to = next_choice(b, i, {Direction(d), true}, round);
          if (to != next_choice(b, i, {Direction(d), true}, round, 1280, 720)) std::printf("the size of the screen matters: choice %zu, direction %d\n", i, d), ok = false;
          got += to ? char('0' + *to) : '.';
        }
        got += ' ';
      }
      std::printf("%s %s: %s\n", movie, choice.c_str(), got.c_str());
      ok &= got == expected && all_reached(b);
    };
    const std::string w = "main/window/dmm_main";
    // In the original: 0 left stays, 0 down 4, 0 right 1, 1 down 5, 2 right 3, 2 down 6, 3 up stays, 3 down 6, 3 left 2, 4 up 0, 4 right 5, 5 left 4,
    // 5 right 6, 6 left 5, 6 right 3. Down from the lower row leaves the page there (the caller's business).
    page("topModeSelectDMM", {{"main/window", "dmmMain"}, {w, "menu_top"}, {w + "/p_topMenu", "topMenu_frameInReturn"}},
         w + "/p_topMenu/choiceGroup_topMenu/c_topMenu_", 7, false, ".4.1 .502 .613 .62. 0..5 1.46 2.53 ");
    // In the original (Master League): 1 up stays when 0 cannot be taken, 1 down 2.
    page("topModeSelectDMM", {{"main/window", "dmmMain"}, {w, "menu_sub"}, {w + "/p_subMenu", "subMenu_frameInProceed"}},
         w + "/p_subMenu/choiceGroup_tileSub/c_tileSub_", 3, false, ".1.. 02.. 1... ");
    // In the original (Choose Lineup Type): 0 right 1, 1 right 0, 0 left 1.
    page("modeStartType", {}, "main/window/page/choice_", 2, true, "..11 ..00 ");
  } catch (const std::exception& e) { std::printf("error: %s\n", e.what()); ok = false; }
  std::printf("ui focus golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
