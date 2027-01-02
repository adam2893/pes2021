// What a user presses, as a menu gets it: keyboard and controller events in, steps and actions out; and the count of pictures from a clock.
#include <SDL3/SDL.h>

#include <cstdio>

#include "menu_window.h"
#include "sdl/menu_input.h"

using namespace pes;
using platform::MenuButtons;
using ui::Direction;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static SDL_Event key(SDL_Scancode k, bool down, bool repeat = false) {
  SDL_Event e{};
  e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
  e.key.scancode = k; e.key.down = down; e.key.repeat = repeat;
  return e;
}
static SDL_Event button(SDL_GamepadButton b, bool down) {
  SDL_Event e{};
  e.type = down ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
  e.gbutton.button = Uint8(b); e.gbutton.down = down;
  return e;
}
static SDL_Event stick(SDL_GamepadAxis a, int value) {
  SDL_Event e{};
  e.type = SDL_EVENT_GAMEPAD_AXIS_MOTION;
  e.gaxis.axis = Uint8(a); e.gaxis.value = Sint16(value);
  return e;
}
static bool is(const platform::MenuInput& in, Direction d, bool fresh) { return in.step && in.step->direction == d && in.step->fresh == fresh; }

// Two controllers that exist only in SDL: the first operates the menus, the second is a guest.
static void guests() {
  if (!SDL_Init(SDL_INIT_GAMEPAD)) { std::printf("FAIL no controllers: %s\n", SDL_GetError()); ++failures; return; }
  MenuButtons b;
  const auto pass_on = [&] { SDL_Event e; while (SDL_PollEvent(&e)) b.take(e); };
  const auto attach = [] {
    SDL_VirtualJoystickDesc d;
    SDL_INIT_INTERFACE(&d);
    d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    d.naxes = SDL_GAMEPAD_AXIS_COUNT;
    d.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    return SDL_AttachVirtualJoystick(&d);
  };
  const SDL_JoystickID first = attach(), second = attach();
  CHECK(first && second);
  pass_on();
  auto in = b.next(0);
  CHECK(in.guests[0].connected && !in.guests[1].connected);
  const auto press = [&](SDL_JoystickID id, SDL_GamepadButton which, bool down) { SDL_Event e = button(which, down); e.gbutton.which = id; b.take(e); };
  press(second, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true), press(second, SDL_GAMEPAD_BUTTON_NORTH, true), press(second, SDL_GAMEPAD_BUTTON_EAST, true);
  in = b.next(16);
  CHECK(in.guests[0].sideways == 1 && in.guests[0].y && !in.step && !in.y && !in.back);   // a guest does not operate the menus
  CHECK(b.next(32).guests[0].sideways == 0);
  press(first, SDL_GAMEPAD_BUTTON_DPAD_LEFT, true);
  in = b.next(48);
  CHECK(is(in, Direction::left, true) && in.guests[0].sideways == 0);
  SDL_DetachVirtualJoystick(second);
  pass_on();
  CHECK(!b.next(64).guests[0].connected);
  SDL_DetachVirtualJoystick(first);
  pass_on();
}

int main() {
  guests();
  {  // a tap shorter than a picture counts once; a held key repeats by the original's rhythm, whatever the system repeats
    MenuButtons b;
    b.take(key(SDL_SCANCODE_DOWN, true)), b.take(key(SDL_SCANCODE_DOWN, false));
    CHECK(is(b.next(0), Direction::down, true) && !b.next(16).step);
    b.take(key(SDL_SCANCODE_RIGHT, true));
    CHECK(is(b.next(100), Direction::right, true));
    for (uint64_t t = 116; t < 430; t += 16) { b.take(key(SDL_SCANCODE_RIGHT, true, true)); CHECK(!b.next(t).step); }
    CHECK(is(b.next(434), Direction::right, false) && !b.next(450).step && is(b.next(501), Direction::right, false));
    b.take(key(SDL_SCANCODE_RIGHT, false));
    CHECK(!b.next(700).step);
  }
  {  // confirm and back: once for each press
    MenuButtons b;
    b.take(key(SDL_SCANCODE_RETURN, true)), b.take(button(SDL_GAMEPAD_BUTTON_EAST, true));
    const auto in = b.next(0);
    CHECK(in.confirm && in.back && !in.step);
    b.take(key(SDL_SCANCODE_RETURN, true, true));
    CHECK(!b.next(16).confirm && !b.next(32).back);
    b.take(button(SDL_GAMEPAD_BUTTON_SOUTH, true));
    CHECK(b.next(48).confirm);
    b.take(button(SDL_GAMEPAD_BUTTON_NORTH, true));
    CHECK(b.next(64).y && !b.next(80).y);
    b.take(key(SDL_SCANCODE_W, true));
    CHECK(b.next(96).y);
  }
  {  // while letters are typed the keys that are letters press no button
    MenuButtons b;
    b.typing(true);
    SDL_Event e{};
    e.type = SDL_EVENT_TEXT_INPUT; e.text.text = "d\xC3\xBC";
    b.take(key(SDL_SCANCODE_D, true)), b.take(e), b.take(key(SDL_SCANCODE_D, false)), b.take(key(SDL_SCANCODE_SPACE, true)), b.take(key(SDL_SCANCODE_BACKSPACE, true));
    const auto in = b.next(0);
    CHECK(in.typed == "d\xC3\xBC" && in.erase && !in.back && !in.confirm && !in.step);
    b.take(key(SDL_SCANCODE_BACKSPACE, true, true)), b.take(key(SDL_SCANCODE_RETURN, true));
    const auto end = b.next(16);
    CHECK(end.erase && end.confirm && end.typed.empty());
    b.typing(false);
    b.take(e), b.take(key(SDL_SCANCODE_D, true));
    const auto out = b.next(32);
    CHECK(out.back && out.typed.empty() && !out.erase);
  }
  {  // the third button and the two triggers: once for each press; a trigger counts half way and has to come well back before it counts anew
    MenuButtons b;
    b.take(key(SDL_SCANCODE_A, true)), b.take(key(SDL_SCANCODE_HOME, true));
    auto in = b.next(0);
    CHECK(in.x && in.trigger == -1 && !in.y && !in.turn);
    b.take(key(SDL_SCANCODE_A, true, true));
    CHECK(!b.next(16).x);
    b.take(button(SDL_GAMEPAD_BUTTON_WEST, true)), b.take(key(SDL_SCANCODE_END, true));
    in = b.next(32);
    CHECK(in.x && in.trigger == 1);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 9000));
    CHECK(!b.next(48).trigger);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 20000));
    CHECK(b.next(64).trigger == -1);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 15000)), b.take(stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 20000));
    CHECK(!b.next(80).trigger);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFT_TRIGGER, 0)), b.take(stick(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767));
    CHECK(b.next(96).trigger == 1 && !b.next(112).trigger);
  }
  {  // "Change News Story" and the formations: once for each lean of the other stick; comma and full stop on a keyboard
    MenuButtons b;
    b.take(stick(SDL_GAMEPAD_AXIS_RIGHTX, 9000));
    CHECK(!b.next(0).flick);
    b.take(stick(SDL_GAMEPAD_AXIS_RIGHTX, 30000));
    CHECK(b.next(16).flick == 1 && !b.next(32).flick);
    b.take(stick(SDL_GAMEPAD_AXIS_RIGHTX, 0)), b.take(stick(SDL_GAMEPAD_AXIS_RIGHTX, -30000));
    CHECK(b.next(48).flick == -1);
    b.take(key(SDL_SCANCODE_COMMA, true));
    CHECK(b.next(64).flick == -1);
    b.take(key(SDL_SCANCODE_PERIOD, true));
    CHECK(b.next(80).flick == 1 && !b.next(96).flick);
  }
  {  // Help
    MenuButtons b;
    b.take(key(SDL_SCANCODE_B, true));
    CHECK(b.next(0).help && !b.next(16).help);
    b.take(button(SDL_GAMEPAD_BUTTON_BACK, true));
    CHECK(b.next(32).help && !b.next(48).help);
    b.take(key(SDL_SCANCODE_M, true));
    CHECK(b.next(64).menu && !b.next(80).menu);
    b.take(button(SDL_GAMEPAD_BUTTON_START, true));
    CHECK(b.next(96).menu && !b.next(112).menu);
  }
  {  // the cross, and the stick: half way counts, and it has to come well back before it counts anew
    MenuButtons b;
    b.take(button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, true));
    CHECK(is(b.next(0), Direction::left, true));
    b.take(button(SDL_GAMEPAD_BUTTON_DPAD_LEFT, false));
    CHECK(!b.next(16).step);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFTY, 9000));
    CHECK(!b.next(32).step);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFTY, 20000));
    CHECK(is(b.next(48), Direction::down, true));
    b.take(stick(SDL_GAMEPAD_AXIS_LEFTY, 15000)), b.take(stick(SDL_GAMEPAD_AXIS_LEFTY, 17000));
    CHECK(!b.next(64).step);
    b.take(stick(SDL_GAMEPAD_AXIS_LEFTY, -32768));
    CHECK(!b.next(80).step && is(b.next(400), Direction::up, false));   // as the original: its wait ends only when no direction is held
    b.take(stick(SDL_GAMEPAD_AXIS_RIGHTX, 32767));   // the other stick moves nothing
    b.take(stick(SDL_GAMEPAD_AXIS_LEFTY, 0));
    CHECK(!b.next(500).step);
  }
  {  // a controller that is pulled out and a window that loses the keyboard leave nothing pressed
    MenuButtons b;
    b.take(button(SDL_GAMEPAD_BUTTON_DPAD_UP, true)), b.take(key(SDL_SCANCODE_LEFT, true));
    CHECK(is(b.next(0), Direction::up, true));
    SDL_Event e{};
    e.type = SDL_EVENT_GAMEPAD_REMOVED, b.take(e);
    CHECK(is(b.next(400), Direction::left, false));
    e = {}, e.type = SDL_EVENT_WINDOW_FOCUS_LOST, b.take(e);
    CHECK(!b.next(800).step);
  }
  {  // 60 a second: every number once on a screen of that rhythm, though the calls are up to 8 ms off; half the calls on a faster one; none lost after a pause
    platform::PictureClock even;
    bool each = true;
    for (uint32_t i = 1; i <= 600; ++i) each = each && even.at((i + (i % 3 == 0 ? 0.45 : i % 3 == 1 ? -0.45 : 0)) / 60) == i;
    CHECK(each);
    platform::PictureClock fast;
    uint32_t last = 0;
    for (int i = 1; i <= 288; ++i) { const uint32_t n = fast.at(i / 144.0); CHECK(n == last || n == last + 1); last = n; }
    CHECK(last == 120 && fast.at(5) == 300 && fast.at(4.9) == 300);
  }
  std::printf(failures ? "menu input: FAILED\n" : "menu input: ok\n");
  return failures ? 1 : 0;
}
