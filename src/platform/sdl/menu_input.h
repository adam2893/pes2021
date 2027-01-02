// Keyboard and controller as a menu's neutral actions. Fed with SDL's events, so that a test can press the buttons.
// The keys are those of the original as its running program answered them (Enter, X, Escape, D, W, A, Q, E, Z, C); Space, Backspace, Page Up and Down, Home,
// End, R, comma and full stop are ours beside them. The controller's buttons are the ones its screens name at their foot (register UI-P6).
#pragma once
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gamepad.h>

#include <array>
#include <string>

#include "../menu_window.h"

namespace pes::platform {

class MenuButtons {
 public:
  MenuButtons() = default;
  ~MenuButtons();
  MenuButtons(const MenuButtons&) = delete;
  MenuButtons& operator=(const MenuButtons&) = delete;

  void take(const SDL_Event& e);          // opens and closes controllers as they come and go
  void typing(bool on) { typing_ = on; }  // letters are letters: of the keys only the arrows, Enter, Escape and Backspace do something else
  MenuInput next(uint64_t now_ms);        // what counts for the next picture

 private:
  struct Source { ui::DirectionRepeat::Buttons held{}; };   // keyboard, cross and stick each hold their own directions
  void press(Source& from, ui::Direction d, bool down);

  Source keys_, cross_, stick_;
  ui::DirectionRepeat::Buttons pressed_{};                  // since the last picture
  bool confirm_ = false, back_ = false, y_ = false, x_ = false, stick_pressed_ = false, help_ = false, menu_ = false;
  std::array<bool, 2> confirming_{};                        // the button is down: of the keyboard, of the controller
  std::array<float, 2> lean_{};                             // of the left stick
  int turn_ = 0, trigger_ = 0, flick_ = 0;
  int leant_ = 0;                                           // where the right stick is
  bool typing_ = false, erase_ = false;
  std::string typed_;
  std::array<bool, 2> pulled_{};                            // the triggers
  ui::DirectionRepeat repeat_;
  SDL_Gamepad* controller_ = nullptr;                       // the first one; together with the keyboard it operates the menus
  // The others, each at a place of its own from when it comes until it goes.
  struct Guest {
    SDL_Gamepad* pad = nullptr;
    int leant = 0;                                          // where its left stick is
    std::array<bool, 2> pulled{};
    GuestPad pressed;
  };
  std::array<Guest, MenuInput::kGuests> guests_{};
  void take_guest(Guest& g, const SDL_Event& e);
};

}  // namespace pes::platform
