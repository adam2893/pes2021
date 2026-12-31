// The graphics card against the software drawer (ui/raster.h), in windows of several sizes and shapes. First with made-up pictures, then, with
// PES_DATA, the original's main menu at rest and in movement. Skipped without a graphics card that SDL can use.
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "screens/main_menu_view.h"
#include "sdl/menu_renderer.h"
#include "ui/raster.h"
#include "vfs/vfs.h"

using namespace pes;
static int failures = 0;

// Limits: a card samples with 8 bits of fraction and unpacks BC3 by its own rounding, so 2 of 255 is no fault; an edge that falls on the middle of a pixel may
// belong to the other side, so a few pixels may differ more.
static void compare(SDL_GPUDevice* device, const char* what, const ui::DrawList& list, uint32_t w, uint32_t h) {
  const auto got = platform::menu_picture(device, list, w, h);
  const platform::StagePlace at = platform::stage_place(w, h);
  ui::Canvas stage(int(at.width + 0.999f), int(at.height + 0.999f));
  for (size_t k = 3; k < stage.rgba.size(); k += 4) stage.rgba[k] = 1;
  ui::rasterise(list, stage, at.width / 1920);
  const auto want = stage.rgba8();
  size_t over = 0, beside = 0;
  int worst = 0;
  for (uint32_t y = 0; y < h; ++y)
    for (uint32_t x = 0; x < w; ++x) {
      const int sx = int(x) - int(at.x), sy = int(y) - int(at.y);
      const uint8_t* p = &got[(size_t(y) * w + x) * 4];
      if (sx < 0 || sy < 0 || sx >= stage.width || sy >= stage.height) { beside += p[0] || p[1] || p[2]; continue; }
      const uint8_t* q = &want[(size_t(sy) * size_t(stage.width) + size_t(sx)) * 4];
      int d = 0;
      for (int k = 0; k < 3; ++k) d = std::max(d, std::abs(int(p[k]) - int(q[k])));
      over += d > 2;
      worst = std::max(worst, d);
    }
  const double part = 100.0 * double(over) / (double(stage.width) * stage.height);
  const bool ok = part < 0.01 && beside == 0;
  std::printf("%s, %u x %u: %.4f %% of the pixels differ by more than 2 of 255 (largest %d), %zu drawn beside the stage%s\n", what, w, h, part, worst, beside, ok ? "" : "  FAIL");
  failures += !ok;
}

static ui::Draw quad(std::shared_ptr<const ui::Image> image, float x, float y, float w, float h, ui::Mask mask = ui::Mask::none, float alpha = 1) {
  ui::Draw d;
  d.image = std::move(image); d.mask = mask; d.mul[3] = alpha;
  const ui::Vertex a{x, y, 0, 0, {255, 200, 255, 255}}, b{x + w, y, 1, 0, {255, 255, 255, 255}}, c{x, y + h, 0, 1, {255, 255, 90, 255}}, e{x + w, y + h, 1, 1, {30, 255, 255, 255}};
  d.vertices = {a, b, c, c, b, e};
  return d;
}

static ui::DrawList made_up() {
  auto plain = std::make_shared<ui::Image>(ui::Image{2, 2, {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 255, 255, 255, 255, 40}, "plain"});
  auto packed = std::make_shared<ui::Image>(ui::Image{8, 4, {}, "packed", ui::Image::Form::bc3});
  for (int i = 0; i < 32; ++i) packed->bytes.push_back(uint8_t(i * 37 + 11));
  ui::DrawList list{quad(nullptr, 0, 0, 1920, 1080), quad(plain, 100, 100, 700, 500), quad(packed, 900, 90, 640, 320, ui::Mask::none, 0.7f)};
  list.push_back(quad(nullptr, 300, 700, 500, 200, ui::Mask::open));
  list.push_back(quad(plain, 200, 650, 1200, 300, ui::Mask::inside));
  list.push_back({}), list.back().mask = ui::Mask::close;
  list.push_back(quad(packed, 1700, 900, 400, 400));   // over the stage's edge: what is outside stays unseen
  list.back().add[0] = 0.25f;
  list.push_back(quad(nullptr, 150, 420, 1500, 640, ui::Mask::none, 0.8f));   // a panel that blurs what lies under it
  list.back().softens = true;
  list.push_back(quad(plain, 400, 800, 200, 100));
  return list;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  int code = 0;
  if (!SDL_Init(SDL_INIT_VIDEO)) { std::printf("skipped: %s\n", SDL_GetError()); return 77; }
  SDL_GPUDevice* device = nullptr;
  try { device = platform::menu_device(); } catch (const std::exception& e) { std::printf("skipped: %s\n", e.what()); return 77; }
  std::printf("graphics: %s\n", SDL_GetGPUDeviceDriver(device));
  try {
    constexpr uint32_t kSizes[][2] = {{1280, 720}, {1920, 1080}, {2560, 1440}, {1600, 1200}, {1720, 720}, {1111, 707}};
    for (const auto& s : kSizes) compare(device, "made up", made_up(), s[0], s[1]);
    if (data && *data) {
      vfs::Vfs files;
      files.mount_game(data);
      ui::Library lib([&](const std::string& p) { return files.read(p); }, "use");
      for (const char* p : {"cmnTexture", "cmnTexturePes", "cmnPlate", "cmnPartsPrimitive", "cmnPartsComposite"}) lib.open("common/menu/system/" + std::string(p) + ".bin");
      menu::MainMenu menu([](const menu::MainChoice& c) { return c.kind != menu::MainChoice::Kind::mode_from || c.from != menu::MainChoice::From::automatic_save; });
      screens::MainMenuView view(lib, menu, {}, 0);
      const ui::DrawList rest = view.draw(300);
      for (const auto& s : kSizes) compare(device, "main menu at rest", rest, s[0], s[1]);
      compare(device, "main menu coming in", view.draw(12), 1280, 720);
      view.confirm(300);
      compare(device, "Kick Off coming in", view.draw(307), 1280, 720);
      compare(device, "Kick Off at rest", view.draw(600), 1920, 1080);
      view.back(600);
      for (const uint32_t at : {700u, 710u}) view.move({ui::Direction::down, true}, at);
      compare(device, "below the menu", view.draw(800), 1920, 1080);
    } else {
      std::printf("skipped: the original's menu (PES_DATA not set)\n");
      code = 77;
    }
  } catch (const std::exception& e) { std::printf("error: %s\n", e.what()); ++failures; }
  SDL_DestroyGPUDevice(device);
  SDL_Quit();
  std::printf("menu renderer: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : code;
}
