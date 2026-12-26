// A build without SDL3: everything that runs in a terminal works, the window does not.
#include <cstdio>

#include "window.h"

namespace pes::platform {

int open_window(const WindowRequest&) {
    std::fprintf(stderr, "this build has no window (SDL3 was missing); docs/build.md\n");
    return 1;
}

std::string own_folder(const char*) { return ""; }

}  // namespace pes::platform
