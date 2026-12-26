#pragma once
// The program's window, behind an interface without a graphics library: sdl/window.cpp, or no_window.cpp in a build without SDL3.
#include <string>

namespace pes::ftex { struct Texture; }

namespace pes::platform {

struct WindowRequest {
    const ftex::Texture* show = nullptr;  // scaled into the window; nothing: the cleared screen
    long frames = -1;                     // closes after so many presented frames; -1: when the user closes it
    const char* snapshot = nullptr;       // file for the last frame as a BMP
};
int open_window(const WindowRequest& r);  // the program's exit code

std::string own_folder(const char* name);  // where the system wants a program's own files; empty when it names no place

}  // namespace pes::platform
