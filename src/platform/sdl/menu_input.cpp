#include "menu_input.h"

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace pes::platform {
namespace {
using ui::Direction;
constexpr int kStickOn = 32767 / 2, kStickOff = 32767 / 3;   // apart, so that a stick held near the edge does not press again and again
}  // namespace

MenuButtons::~MenuButtons() {
  if (controller_) SDL_CloseGamepad(controller_);
  for (const Guest& g : guests_) if (g.pad) SDL_CloseGamepad(g.pad);
}

void MenuButtons::press(Source& from, Direction d, bool down) {
  bool& held = from.held[size_t(d)];
  if (down && !held) pressed_[size_t(d)] = true;
  held = down;
}

namespace {
// Of a control that is let go at a third and counts at a half: 1, -1 or 0 for its middle.
int leaning(int value, int before) { return std::abs(value) > (before ? kStickOff : kStickOn) ? (value > 0 ? 1 : -1) : 0; }
}  // namespace

void MenuButtons::take_guest(Guest& g, const SDL_Event& e) {
  if (e.type == SDL_EVENT_GAMEPAD_REMOVED) {
    SDL_CloseGamepad(g.pad);
    g = {};
  } else if (e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN) {
    if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_LEFT) g.pressed.sideways = -1;
    if (e.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_RIGHT) g.pressed.sideways = 1;
    if (e.gbutton.button == SDL_GAMEPAD_BUTTON_NORTH) g.pressed.y = true;
  } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX) {
    const int to = leaning(e.gaxis.value, g.leant);
    if (to && to != g.leant) g.pressed.sideways = to;
    g.leant = to;
  } else if (e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION && (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER)) {
    const bool right = e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
    bool& held = g.pulled[right];
    const bool now = leaning(e.gaxis.value, held) > 0;
    if (now && !held) g.pressed.trigger = right ? 1 : -1;
    held = now;
  }
}

void MenuButtons::take(const SDL_Event& e) {
  const bool of_pad = e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_UP || e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION || e.type == SDL_EVENT_GAMEPAD_REMOVED;
  if (of_pad) {
    const SDL_JoystickID which = e.type == SDL_EVENT_GAMEPAD_AXIS_MOTION ? e.gaxis.which : e.type == SDL_EVENT_GAMEPAD_REMOVED ? e.gdevice.which : e.gbutton.which;
    for (Guest& g : guests_) if (g.pad && SDL_GetGamepadID(g.pad) == which) { take_guest(g, e); return; }
  }
  const bool down = e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
  switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
      if (typing_ && down && e.key.scancode == SDL_SCANCODE_BACKSPACE) { erase_ = true; break; }   // held, it goes on in the system's rhythm
      if (e.key.repeat) break;   // the original's own rhythm counts, not the system's
      if (typing_ && down)
        switch (e.key.scancode) {
          case SDL_SCANCODE_UP: case SDL_SCANCODE_DOWN: case SDL_SCANCODE_LEFT: case SDL_SCANCODE_RIGHT: case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER: case SDL_SCANCODE_ESCAPE: break;
          default: return;
        }
      switch (e.key.scancode) {
        case SDL_SCANCODE_UP: press(keys_, Direction::up, down); break;
        case SDL_SCANCODE_DOWN: press(keys_, Direction::down, down); break;
        case SDL_SCANCODE_LEFT: press(keys_, Direction::left, down); break;
        case SDL_SCANCODE_RIGHT: press(keys_, Direction::right, down); break;
        case SDL_SCANCODE_RETURN:
        case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_X:
        case SDL_SCANCODE_SPACE: confirm_ |= down; confirming_[0] = down; break;
        case SDL_SCANCODE_ESCAPE:
        case SDL_SCANCODE_D:
        case SDL_SCANCODE_BACKSPACE: back_ |= down; break;
        case SDL_SCANCODE_W: y_ |= down; break;
        case SDL_SCANCODE_A: x_ |= down; break;
        case SDL_SCANCODE_COMMA: if (down) flick_ = -1; break;
        case SDL_SCANCODE_PERIOD: if (down) flick_ = 1; break;
        case SDL_SCANCODE_R: stick_pressed_ |= down; break;
        case SDL_SCANCODE_B: help_ |= down; break;
        case SDL_SCANCODE_M: menu_ |= down; break;
        case SDL_SCANCODE_Q:
        case SDL_SCANCODE_PAGEUP: if (down) turn_ = -1; break;
        case SDL_SCANCODE_E:
        case SDL_SCANCODE_PAGEDOWN: if (down) turn_ = 1; break;
        case SDL_SCANCODE_Z:
        case SDL_SCANCODE_HOME: if (down) trigger_ = -1; break;
        case SDL_SCANCODE_C:
        case SDL_SCANCODE_END: if (down) trigger_ = 1; break;
        default: break;
      }
      break;
    case SDL_EVENT_TEXT_INPUT:
      if (typing_) typed_ += e.text.text;
      break;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP:
      switch (e.gbutton.button) {
        case SDL_GAMEPAD_BUTTON_DPAD_UP: press(cross_, Direction::up, down); break;
        case SDL_GAMEPAD_BUTTON_DPAD_DOWN: press(cross_, Direction::down, down); break;
        case SDL_GAMEPAD_BUTTON_DPAD_LEFT: press(cross_, Direction::left, down); break;
        case SDL_GAMEPAD_BUTTON_DPAD_RIGHT: press(cross_, Direction::right, down); break;
        case SDL_GAMEPAD_BUTTON_SOUTH: confirm_ |= down; confirming_[1] = down; break;
        case SDL_GAMEPAD_BUTTON_EAST: back_ |= down; break;
        case SDL_GAMEPAD_BUTTON_NORTH: y_ |= down; break;
        case SDL_GAMEPAD_BUTTON_WEST: x_ |= down; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_STICK: stick_pressed_ |= down; break;
        case SDL_GAMEPAD_BUTTON_BACK: help_ |= down; break;
        case SDL_GAMEPAD_BUTTON_START: menu_ |= down; break;
        case SDL_GAMEPAD_BUTTON_LEFT_SHOULDER: if (down) turn_ = -1; break;
        case SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER: if (down) turn_ = 1; break;
        default: break;
      }
      break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: {
      if (e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER || e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) {
        const bool right = e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
        bool& held = pulled_[right];
        const bool now = e.gaxis.value > (held ? kStickOff : kStickOn);
        if (now && !held) trigger_ = right ? 1 : -1;
        held = now;
        break;
      }
      if (e.gaxis.axis == SDL_GAMEPAD_AXIS_RIGHTX) {
        const int value = e.gaxis.value, to = std::abs(value) > (leant_ ? kStickOff : kStickOn) ? (value > 0 ? 1 : -1) : 0;
        if (to && to != leant_) flick_ = to;
        leant_ = to;
        break;
      }
      if (e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTX && e.gaxis.axis != SDL_GAMEPAD_AXIS_LEFTY) break;
      const bool level = e.gaxis.axis == SDL_GAMEPAD_AXIS_LEFTX;
      lean_[level ? 0 : 1] = std::max(-1.0f, float(e.gaxis.value) / 32767);
      const Direction less = level ? Direction::left : Direction::up, more = level ? Direction::right : Direction::down;
      const auto beyond = [&](Direction d, int value) { return value > (stick_.held[size_t(d)] ? kStickOff : kStickOn); };
      press(stick_, less, beyond(less, -int(e.gaxis.value)));
      press(stick_, more, beyond(more, int(e.gaxis.value)));
      break;
    }
    case SDL_EVENT_GAMEPAD_ADDED:
      if (!controller_) controller_ = SDL_OpenGamepad(e.gdevice.which);
      else if (SDL_GetGamepadID(controller_) != e.gdevice.which) {
        const auto free = std::find_if(guests_.begin(), guests_.end(), [](const Guest& g) { return !g.pad; });
        if (free != guests_.end()) free->pad = SDL_OpenGamepad(e.gdevice.which);
      }
      break;
    case SDL_EVENT_GAMEPAD_REMOVED:
      if (controller_ && SDL_GetGamepadID(controller_) == e.gdevice.which) SDL_CloseGamepad(std::exchange(controller_, nullptr));
      cross_ = stick_ = {};   // nothing stays pressed
      pulled_ = {};
      lean_ = {};
      leant_ = 0;
      confirming_[1] = false;
      break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: keys_ = {}; confirming_[0] = false; break;   // the releases go to another window
    default: break;
  }
}

MenuInput MenuButtons::next(uint64_t now_ms) {
  ui::DirectionRepeat::Buttons held;
  for (size_t i = 0; i < held.size(); ++i) held[i] = keys_.held[i] || cross_.held[i] || stick_.held[i] || pressed_[i];   // a short tap counts too
  MenuInput in{repeat_.step(now_ms, held, pressed_), std::exchange(confirm_, false), std::exchange(back_, false), std::exchange(y_, false), std::exchange(turn_, 0), std::exchange(trigger_, 0), std::exchange(x_, false), std::exchange(typed_, {}), std::exchange(erase_, false), confirming_[0] || confirming_[1], lean_, std::exchange(flick_, 0), std::exchange(stick_pressed_, false), std::exchange(help_, false), std::exchange(menu_, false), {}, held};
  for (size_t i = 0; i < guests_.size(); ++i) {
    in.guests[i] = std::exchange(guests_[i].pressed, {});
    in.guests[i].connected = guests_[i].pad != nullptr;
  }
  pressed_ = {};
  return in;
}

}  // namespace pes::platform
