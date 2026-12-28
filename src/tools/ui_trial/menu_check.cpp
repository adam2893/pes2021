// The program's own menu renderer (platform/sdl/menu_renderer.h) on a machine without the game: draws a list file (ui_screen --list) and random BC3 blocks beside
// it, and compares with the software drawer.   usage: ui_menu_check <list.pul>
#include <SDL3/SDL.h>

#include "list_file.h"
#include "measure.h"
#include "sdl/menu_renderer.h"

int main(int argc, char** argv) try {
  using namespace pes;
  if (argc < 2 || !SDL_Init(SDL_INIT_VIDEO)) { std::fprintf(stderr, "usage: ui_menu_check <list.pul>; %s\n", SDL_GetError()); return 2; }
  ui::DrawList list = ui::trial::read_list(argv[1]);
  auto packed = std::make_shared<ui::Image>(ui::Image{64, 64, std::vector<uint8_t>(64 * 64), "random", ui::Image::Form::bc3});
  uint32_t n = 1;
  for (uint8_t& b : packed->bytes) n = n * 1664525 + 1013904223, b = uint8_t(n >> 24);
  ui::Draw d;
  d.image = packed;
  d.vertices = {{0, 0, 0, 0}, {256, 0, 1, 0}, {0, 256, 0, 1}, {0, 256, 0, 1}, {256, 0, 1, 0}, {256, 256, 1, 1}};
  list.push_back(d);
  SDL_GPUDevice* device = platform::menu_device();
  std::printf("driver %s, %zu draws\n", SDL_GetGPUDeviceDriver(device), list.size());
  ui::trial::compare(list, platform::menu_picture(device, list, ui::trial::kWidth, ui::trial::kHeight), "the program's renderer");
  SDL_DestroyGPUDevice(device);
  SDL_Quit();
  return 0;
} catch (const std::exception& e) { std::fprintf(stderr, "ui_menu_check: %s\n", e.what()); return 1; }
