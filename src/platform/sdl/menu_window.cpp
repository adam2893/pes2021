#include "../menu_window.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <memory>
#include <stdexcept>
#include <utility>
#include <vector>

#include "menu_input.h"
#include "menu_renderer.h"
#include "scene_renderer.h"

namespace pes::platform {
namespace {

[[noreturn]] void fail(const char* what) { throw std::runtime_error(std::string(what) + ": " + SDL_GetError()); }

// SDL, its window and its device, given back in the right order however the function is left.
struct Screen {
  SDL_Window* window = nullptr;
  SDL_GPUDevice* device = nullptr;
  Screen() {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) fail("SDL_Init");
    window = SDL_CreateWindow("PES 2021", 1280, 720, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window) fail("window");
    SDL_SetWindowMinimumSize(window, 640, 360);
    device = menu_device();
    if (!SDL_ClaimWindowForGPUDevice(device, window)) fail("window for the graphics card");
  }
  ~Screen() {
    if (device) SDL_ReleaseWindowFromGPUDevice(device, window), SDL_DestroyGPUDevice(device);
    SDL_DestroyWindow(window);
    SDL_Quit();
  }
  Screen(const Screen&) = delete;
  Screen& operator=(const Screen&) = delete;
};

void save(SDL_GPUDevice* device, const ui::DrawList& list, uint32_t width, uint32_t height, const scene::Scene* stage, const std::string& path) {
  std::unique_ptr<SceneRenderer> scenes;
  const MenuRenderer::Below below = [&](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, uint32_t w, uint32_t h) { scenes->draw(commands, *stage, target, w, h); };
  if (stage) scenes = std::make_unique<SceneRenderer>(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
  const std::vector<uint8_t> rgba = menu_picture(device, list, width, height, stage ? below : MenuRenderer::Below{});
  SDL_Surface* s = SDL_CreateSurfaceFrom(int(width), int(height), SDL_PIXELFORMAT_RGBA32, const_cast<uint8_t*>(rgba.data()), int(width * 4));
  const bool written = s && SDL_SaveBMP(s, path.c_str());
  SDL_DestroySurface(s);
  if (!written) fail(path.c_str());
  std::printf("wrote %s\n", path.c_str());
}

}  // namespace

int run_menu_window(const MenuWindow& w) {
  Screen screen;
  std::printf("graphics: %s\n", SDL_GetGPUDeviceDriver(screen.device));
  MenuRenderer renderer(screen.device, SDL_GetGPUSwapchainTextureFormat(screen.device, screen.window));
  std::unique_ptr<SceneRenderer> scenes;   // as long as there is a stage: its models fill the card
  const scene::Scene* stage = nullptr;
  const MenuRenderer::Below below = [&](SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target, uint32_t w, uint32_t h) { scenes->draw(commands, *stage, target, w, h); };
  MenuButtons buttons;
  PictureClock clock;
  std::vector<double> own, between;   // milliseconds: our work for a picture, from picture to picture
  std::string title;
  ui::DrawList list;
  uint32_t width = 0, height = 0;
  long shown = 0;
  const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(screen.window));
  const uint64_t period = uint64_t(1e9 / (mode && mode->refresh_rate > 0 ? double(mode->refresh_rate) : 60.0));
  const uint64_t begun = SDL_GetTicksNS();
  uint64_t before = begun, stood = 0;   // stood: the time of long work, in which the menus wait
  for (bool runs = true; runs && (w.frames < 0 || shown < w.frames);) {
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(screen.device);
    SDL_GPUTexture* target = nullptr;
    if (!commands || !SDL_WaitAndAcquireGPUSwapchainTexture(commands, screen.window, &target, &width, &height)) fail("picture of the window");
    if (const uint64_t since = SDL_GetTicksNS() - before; since < period / 2) SDL_DelayNS(period - since);   // out of sight the screen gives no rhythm
    const uint64_t start = SDL_GetTicksNS();   // after the wait for the screen, so that what is pressed until now counts
    for (SDL_Event e; SDL_PollEvent(&e);) {
      if (e.type == SDL_EVENT_QUIT) runs = false;
      buttons.take(e);
    }
    const uint32_t now = clock.at(double(start - begun - stood) / 1e9);
    runs = w.act(buttons.next(start / 1000000), now) && runs;
    if (const uint64_t took = SDL_GetTicksNS() - start; took > 3 * period) stood += took;   // else a movement that begins now would be over before it is seen
    if (const bool types = w.types && w.types(); types != SDL_TextInputActive(screen.window)) {
      if (types) SDL_StartTextInput(screen.window);
      else SDL_StopTextInput(screen.window);
      buttons.typing(types);
    }
    if (w.title && w.title() != title) SDL_SetWindowTitle(screen.window, (title = w.title()).c_str());
    if (target) {   // none while the window is minimised
      list = w.draw(now);
      stage = w.stage ? w.stage() : nullptr;
      if (!stage) scenes.reset();
      else if (!scenes) scenes = std::make_unique<SceneRenderer>(screen.device, SDL_GetGPUSwapchainTextureFormat(screen.device, screen.window));
      renderer.draw(commands, list, target, width, height, stage ? below : MenuRenderer::Below{});
      ++shown;
    }
    if (!SDL_SubmitGPUCommandBuffer(commands)) fail("drawing");
    own.push_back(double(SDL_GetTicksNS() - start) / 1e6);
    between.push_back(double(start - std::exchange(before, start)) / 1e6);
  }
  const double seconds = double(SDL_GetTicksNS() - begun) / 1e9;
  if (own.size() > 2) {
    own.erase(own.begin());                                       // the first one brings the pictures to the card
    between.erase(between.begin(), between.begin() + 2);          // and the second one waits for it
    const auto at = [](std::vector<double>& v, double part) { std::sort(v.begin(), v.end()); return v[size_t(double(v.size() - 1) * part)]; };
    std::printf("%ld pictures of %u x %u in %.1f s: %.1f a second; our work for one: middle %.1f ms, 99 of 100 below %.1f ms, longest %.1f ms; from one to the next: middle %.1f ms, 99 of 100 below %.1f ms\n",
                shown, width, height, seconds, double(shown) / seconds, at(own, 0.5), at(own, 0.99), own.back(), at(between, 0.5), at(between, 0.99));
    std::printf("pictures on the card: %zu MB\n", renderer.picture_bytes() >> 20);
  }
  if (!w.snapshot.empty() && !list.empty()) save(screen.device, list, width, height, stage, w.snapshot);
  return 0;
}

}  // namespace pes::platform
