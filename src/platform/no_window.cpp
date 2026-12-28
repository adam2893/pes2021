// A build without SDL3: everything that runs in a terminal works, the window does not.
#include <cstdio>

#include "practice_view.h"
#include "window.h"

namespace pes::platform {

static int missing() {
    std::fprintf(stderr, "this build has no window (SDL3 was missing); docs/build.md\n");
    return 1;
}

int open_window(const WindowRequest&) { return missing(); }
int run_practice(const std::string&, const PracticeOptions&) { return missing(); }

std::string own_folder(const char*) { return ""; }

}  // namespace pes::platform
