// A window with one live screen of the original's menus: what the user presses goes in, a list of triangles comes out. No type of a graphics
// or input library: sdl/menu_window.cpp, or no_window.cpp in a build without SDL3.
#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>

#include "scene/scene.h"
#include "ui/draw_list.h"
#include "ui/focus.h"

namespace pes::platform {

// A controller beside the one that operates the menus: of use only where a match is prepared.
struct GuestPad {
  bool connected = false;
  int sideways = 0;                                          // pressed just now: left (-1) or right (1)
  bool y = false;
  int trigger = 0;
};

struct MenuInput {
  std::optional<ui::Step> step;
  bool confirm = false, back = false;
  bool y = false;                                            // the upper button; W on the keyboard
  int turn = 0;                                              // the shoulder buttons: a page back (-1) or on (1)
  int trigger = 0;                                           // the triggers below them, the same; Home and End on the keyboard
  bool x = false;                                            // the left button; A on the keyboard
  std::string typed;                                         // UTF-8, while MenuWindow::types says so
  bool erase = false;                                        // the same: the last letter goes
  bool held = false;                                         // the confirm button is down
  std::array<float, 2> stick{};                              // the left stick to the right and down, each -1 to 1
  int flick = 0;                                             // the right stick to the left (-1) or right (1); comma and full stop on the keyboard
  bool stick_pressed = false;                                // the right stick pushed in; R on the keyboard
  bool help = false;                                         // the small button left of the middle; B on the keyboard
  static constexpr size_t kGuests = 7;
  std::array<GuestPad, kGuests> guests{};
  ui::DirectionRepeat::Buttons down{};                       // the directions held now: for the pages that repeat in a time of their own
};

struct MenuWindow {
  // Called once for every shown picture, in this order. `now`: pictures at 60 a second since the window opened, whatever the screen's own rhythm is.
  std::function<bool(const MenuInput&, uint32_t now)> act;   // false: the window closes
  std::function<ui::DrawList(uint32_t now)> draw;
  std::function<const scene::Scene*()> stage;                // what stands behind the triangles in three dimensions; empty or null: nothing. Asked after `draw`
  std::function<bool()> types;                               // whether letters are typed, asked after `act`
  std::function<std::string()> title;                        // the window's title, asked after `act`
  long frames = -1;                                          // closes after so many pictures; -1: when the user closes it
  std::string snapshot;                                      // file for the last picture as a BMP
};
// The program's exit code. Prints how many pictures a second were shown and how long one took. Throws std::runtime_error.
int run_menu_window(const MenuWindow& w);

// Counts pictures at 60 a second from a clock. A screen that shows about 60 a second gets every number once, however unevenly the calls come.
class PictureClock {
 public:
  uint32_t at(double seconds);   // since the start, never earlier than before

 private:
  uint32_t now_ = 0;
};

}  // namespace pes::platform
