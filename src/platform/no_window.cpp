// A build without SDL3: everything that runs in a terminal works, the window does not.
#include <cstdio>
#include <stdexcept>

#include "match_demonstration.h"
#include "menu_window.h"
#include "practice_view.h"
#include "scene_view.h"
#include "window.h"

namespace pes::platform {

static int missing() {
    std::fprintf(stderr, "this build has no window (SDL3 was missing); docs/build.md\n");
    return 1;
}

int open_window(const WindowRequest&) { return missing(); }
int run_menu_window(const MenuWindow&) { return missing(); }
int run_practice(const std::string&, const PracticeOptions&) { return missing(); }
int run_player_view(const std::string&, const PlayerView&) { return missing(); }
double run_match_view(const std::string&, const ViewedMatch&) { throw std::runtime_error("this build has no window (SDL3 was missing); docs/build.md"); }
void save_match_view(const std::string& data_dir, const ViewedMatch& match, const std::string&) { run_match_view(data_dir, match); }

void open_demonstration(Pages&, const CareerSession&, const std::string&, std::shared_ptr<const match::Setup>, uint32_t) { missing(); }

std::string own_folder(const char*) { return ""; }

}  // namespace pes::platform
