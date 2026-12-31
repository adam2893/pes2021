// The whole program behind `pes_host --menu`, operated by key events: from Kick Off to Settings, over a mode that is not there yet, back and in again, to
// "Exit", which ends it. Opens a real window for a moment without taking the keyboard. If a key goes astray it runs its full minute, which the caller sees.
// The keys follow the program's pictures, not the clock: two presses between two pictures count as one, and on a busy machine a picture can take long.
// Twice the arrows and Escape had no effect in a run (UI-P21): every event but the marks goes to stderr, also those of a person, a controller or the system.
#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <thread>

#include "menu_cli.h"

// Called on the thread that adds the event; one call of fprintf is one line.
static bool SDLCALL note(void* program_over, SDL_Event* e) {
  if (e->type >= SDL_EVENT_USER || *static_cast<std::atomic<bool>*>(program_over)) return true;
  char text[256];
  SDL_GetEventDescription(e, text, sizeof text);
  std::fprintf(stderr, "%6.2f s %s\n", double(SDL_GetTicksNS()) / 1e9, text);
  return true;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("skipped: PES_DATA not set\n"); return 77; }
  SDL_SetHint(SDL_HINT_WINDOW_ACTIVATE_WHEN_SHOWN, "0");
  if (!SDL_Init(SDL_INIT_VIDEO)) { std::printf("skipped: %s\n", SDL_GetError()); return 77; }   // and again in the program, which then ends both
  std::atomic<bool> over = false;
  SDL_AddEventWatch(note, &over);
  std::thread user([&] {
    const auto wait = [&](int ms) { for (int i = 0; i < ms && !over; i += 10) std::this_thread::sleep_for(std::chrono::milliseconds(10)); };
    const Uint32 mark = SDL_RegisterEvents(1);   // means nothing to the program, which takes it from the queue with the next picture
    const auto pictures = [&](int count) {
      for (; count > 0 && !over; --count) {
        SDL_Event e{};
        e.type = mark;
        SDL_PushEvent(&e);
        while (!over && SDL_HasEvent(mark)) wait(10);
      }
    };
    for (int n = 0; n == 0 && !over; wait(20)) SDL_free(SDL_GetWindows(&n));
    pictures(60);   // the first ones are being brought
    constexpr SDL_Scancode kRight = SDL_SCANCODE_RIGHT, kDown = SDL_SCANCODE_DOWN, kTake = SDL_SCANCODE_RETURN, kBack = SDL_SCANCODE_ESCAPE;
    for (const SDL_Scancode k : {kRight, kRight, kRight, kTake, kTake, kBack, kTake, kDown, kDown, kDown, kDown, kDown, kTake, kRight, kTake})
      for (const bool down : {true, false}) {
        if (over) return;
        SDL_Event e{};
        e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
        e.key.scancode = k; e.key.down = down;
        SDL_PushEvent(&e);
        pictures(down ? 3 : 14);
      }
  });
  const int code = pes::platform::run_menu({data, "menu_window_saves", "use", 3600, ""});
  over = true;
  user.join();
  SDL_RemoveEventWatch(note, &over);
  return code;
}
