// The scene renderer on the graphics card, with made-up models: what is near hides what is far, a bone moves its model, a back is not drawn, cut-out parts have holes,
// a shadow falls. With the user's install (env PES_DATA) also how long a picture of the original player on the original pitch takes.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "sdl/gpu.h"
#include "sdl/menu_renderer.h"
#include "scene/light.h"
#include "scene/player.h"
#include "scene/stadium.h"
#include "sdl/scene_renderer.h"

using namespace pes;
using scene::Scene;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
constexpr uint32_t kSize = 64;

static scene::Picture plain(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
  ftex::Texture t;
  t.format = ftex::PixelFormat::BGRA8;
  t.width = t.height = 1;
  t.mips = {{b, g, r, a}};
  return std::make_shared<ftex::Texture>(t);
}
// A square of 2 x 2 metres; standing it looks to +z, lying it looks up.
static std::shared_ptr<scene::Model> square(scene::Picture colour, bool lies = false) {
  auto m = std::make_shared<scene::Model>();
  for (const auto& [x, y] : {std::pair{-1.0f, -1.0f}, {1.0f, -1.0f}, {1.0f, 1.0f}, {-1.0f, 1.0f}}) {
    fmdl::Vertex v;
    v.at = lies ? fmdl::Float3{x, 0, -y} : fmdl::Float3{x, y, 0};
    v.normal = lies ? fmdl::Float3{0, 1, 0} : fmdl::Float3{0, 0, 1};
    v.tangent = {1, 0, 0, 1};
    v.weights = {255, 0, 0, 0};
    m->vertices.push_back(v);
  }
  m->indices = {0, 2, 1, 0, 3, 2};  // clockwise from the front, as in the original's files
  m->parts.resize(1);
  m->parts[0].surface.pictures["Base_Tex_SRGB"] = std::move(colour);
  m->parts[0].count = 6;
  return m;
}
struct Colour { int r, g, b; };
static Colour at(const std::vector<uint8_t>& p, uint32_t x, uint32_t y) { const auto* c = &p[(y * kSize + x) * 4]; return {c[0], c[1], c[2]}; }
static bool red(const Colour& c) { return c.r > 80 && c.r > 2 * c.g && c.r > 2 * c.b; }
static bool green(const Colour& c) { return c.g > 80 && c.g > 2 * c.r && c.g > 2 * c.b; }

static float of_half(uint16_t h) {  // no endless numbers in a table of colours
  const int e = h >> 10 & 31, m = h & 1023;
  const float size = e ? std::ldexp(float(m + 1024), e - 25) : std::ldexp(float(m), -24);
  return h >> 15 ? -size : size;
}
// What the original's table of colours makes of a light without glow, counted here from its description in docs/formats/light.md and not with its program.
static std::array<double, 3> by_the_table(const ftex::Texture& table, const std::array<double, 3>& light) {
  constexpr double m1 = 1305.0 / 8192, m2 = 2523.0 / 32, c1 = 107.0 / 128, c2 = 2413.0 / 128, c3 = 2392.0 / 128;
  constexpr double to_wide[3][3] = {{0.627404, 0.329282, 0.0433136}, {0.069097, 0.91954, 0.0113612}, {0.0163916, 0.0880132, 0.895595}};
  constexpr double to_small[3][3] = {{1.66049, -0.587641, -0.0728499}, {-0.12455, 1.1329, -0.0083494}, {-0.0181508, -0.100579, 1.11873}};
  const int n = int(table.width);
  double at[3], out[3] = {};
  for (int i = 0; i < 3; ++i) {
    double y = 0;
    for (int j = 0; j < 3; ++j) y += to_wide[i][j] * light[size_t(j)] * 100 / 10000;
    at[i] = std::pow((c1 + c2 * std::pow(y, m1)) / (1 + c3 * std::pow(y, m1)), m2) * (n - 1);
  }
  for (int corner = 0; corner < 8; ++corner) {
    double share = 1;
    int cell[3];
    for (int i = 0; i < 3; ++i) {
      const int low = std::min(int(at[i]), n - 2), up = corner >> i & 1;
      cell[i] = low + up, share *= up ? at[i] - low : 1 - (at[i] - low);
    }
    for (int i = 0; i < 3; ++i) {
      uint16_t h;
      std::memcpy(&h, table.mips[0].data() + size_t((cell[2] * n + cell[1]) * n + cell[0]) * 8 + size_t(i) * 2, 2);
      out[i] += share * double(of_half(h));
    }
  }
  double seen[3];
  for (int i = 0; i < 3; ++i) {
    const double p = std::pow(out[i], 1 / m2);
    seen[i] = std::pow(std::max(p - c1, 0.0) / (c2 - c3 * p), 1 / m1) * 10000 / 300;
  }
  std::array<double, 3> screen{};
  for (size_t i = 0; i < 3; ++i) screen[i] = 255 * std::pow(std::clamp(to_small[i][0] * seen[0] + to_small[i][1] * seen[1] + to_small[i][2] * seen[2], 0.0, 1.0), 1 / 2.2);
  return screen;
}

// The whole way of a light to the screen with the original's programs: an empty scene, all of one colour.
static void match_finish(SDL_GPUDevice* device, vfs::Vfs& files, scene::Assets& assets) {
  scene::stadium(files, assets, "st002");  // brings its packages
  for (const bool night : {false, true}) {
    scene::Occasion when;
    when.night = night;
    const auto finish = scene::finish_of(assets, "st002", when);
    CHECK(finish && finish->colours->width == 33 && finish->colours->depth == 33);
    if (!finish) continue;
    Scene s;
    s.light.finish = finish;
    const auto lit = [&](const std::array<double, 3>& light) {
      for (size_t i = 0; i < 3; ++i) s.light.sky[i] = float(light[i] / 0.31);  // the background is half the sky, exposed with 0.62 (placeholder PH-G2)
      return at(platform::scene_picture(device, s, kSize, kSize), 32, 32);
    };
    for (const std::array<double, 3>& light : {std::array{0.02, 0.02, 0.02}, {0.18, 0.18, 0.18}, {0.35, 0.1, 0.05}, {0.05, 0.3, 0.1}, {0.1, 0.2, 0.39}}) {
      const Colour seen = lit(light);
      const auto due = by_the_table(*finish->colours, light);
      std::printf("%s: %.2f %.2f %.2f gives %d %d %d, due %.1f %.1f %.1f\n", night ? "night" : "day", light[0], light[1], light[2], seen.r, seen.g, seen.b, due[0], due[1], due[2]);
      CHECK(std::abs(seen.r - due[0]) < 2.5 && std::abs(seen.g - due[1]) < 2.5 && std::abs(seen.b - due[2]) < 2.5);
    }
    // What is above 0.4 comes back from its surroundings, with the weight counted three times: in both blurs of the first pair and in the sums.
    auto strong = std::make_shared<scene::Finish>(*finish);
    strong->glow = 1;
    s.light.finish = strong;
    const Colour seen = lit({0.6, 0.5, 0.3});
    const auto due = by_the_table(*finish->colours, {0.8, 0.6, 0.3});
    std::printf("  with glow %d %d %d, due %.1f %.1f %.1f\n", seen.r, seen.g, seen.b, due[0], due[1], due[2]);
    CHECK(std::abs(seen.r - due[0]) < 2.5 && std::abs(seen.g - due[1]) < 2.5 && std::abs(seen.b - due[2]) < 2.5);
  }
}

int main() {
  if (!SDL_Init(SDL_INIT_VIDEO)) { std::printf("no screen: %s\n", SDL_GetError()); return 1; }
  SDL_GPUDevice* device = platform::menu_device();
  const auto draw = [&](const Scene& s) { return platform::scene_picture(device, s, kSize, kSize); };
  const auto reds = square(plain(220, 20, 20)), greens = square(plain(20, 200, 20));
  const scene::Affine behind = scene::affine({0, 0, 0, 1}, {0.5f, 0, -1}), turned = scene::affine({0, 1, 0, 0}, {});

  Scene s;
  s.camera.eye = {0, 0, 6}, s.camera.target = {0, 0, 0}, s.camera.angle = 40;
  s.light = {.to_sun = {0.3f, 0, 1}, .sun = {1, 1, 1}, .sky = {0.1f, 0.1f, 0.1f}, .ground = {0.1f, 0.1f, 0.1f}};  // weak, so that colours stay far from white
  s.instances = {{reds, {scene::kStill}}, {greens, {behind}}};
  auto p = draw(s);
  std::printf("middle %d %d %d\n", at(p, 32, 32).r, at(p, 32, 32).g, at(p, 32, 32).b);
  CHECK(red(at(p, 32, 32)));
  CHECK(green(at(p, 48, 32)));       // beside the near one the far one shows
  CHECK(!red(at(p, 2, 32)) && !green(at(p, 2, 32)));
  std::swap(s.instances[0], s.instances[1]);
  CHECK(red(at(draw(s), 32, 32)));   // whatever the order
  s.instances = {{reds, {scene::affine({0, 0, 0, 1}, {1.5f, 0, 0})}}};
  p = draw(s);
  CHECK(!red(at(p, 20, 32)) && red(at(p, 50, 32)));
  s.instances = {{reds, {turned}}};
  CHECK(!red(at(draw(s), 32, 32)));  // his back
  auto both = square(plain(220, 20, 20));
  both->parts[0].surface.two_sided = true;
  s.instances = {{both, {turned}}};
  CHECK(red(at(draw(s), 32, 32)));  // drawn from both sides
  auto hole = square(plain(220, 20, 20, 0));
  hole->parts[0].surface.cut_out = true;
  s.instances = {{hole, {scene::kStill}}, {greens, {behind}}};
  CHECK(green(at(draw(s), 40, 32)));

  // From above: a small square over a large one, and the sun from the side.
  s.camera.eye = {0, 8, 0.01f}, s.camera.target = {0, 0, 0}, s.camera.angle = 15;
  s.light.to_sun = {0.7f, 0.7f, 0};
  const auto ground = square(plain(20, 200, 20), true);
  scene::Affine small = scene::affine({0, 0, 0, 1}, {0.5f, 1, 0});
  for (size_t i = 0; i < 3; ++i) small[i][i] = 0.25f;
  s.instances = {{ground, {scene::kStill}}};
  const int bright = at(draw(s), 22, 32).g;
  s.instances.push_back({square(plain(220, 20, 20), true), {small}});
  p = draw(s);
  std::printf("ground %d, in the shadow %d %d %d\n", bright, at(p, 14, 32).g, at(p, 18, 32).g, at(p, 22, 32).g);
  CHECK(at(p, 18, 32).g < bright * 3 / 4);  // half a metre to the other side of the sun
  CHECK(at(p, 32, 6).g > bright * 9 / 10);
  s.instances[0].bones.clear();
  bool refused = false;
  try { platform::SceneRenderer r(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM); SDL_GPUCommandBuffer* c = SDL_AcquireGPUCommandBuffer(device); try { r.draw(c, s, nullptr, kSize, kSize); } catch (...) { SDL_SubmitGPUCommandBuffer(c); throw; } }
  catch (const std::exception&) { refused = true; }
  CHECK(refused);

  if (const char* game = std::getenv("PES_DATA")) {
    vfs::Vfs files;
    files.mount_game(game);
    scene::Assets assets(files);
    const scene::Rig rig(assets);
    match_finish(device, files, assets);
    Scene match;
    match.camera.eye = {3, 1.5f, -2}, match.camera.target = {0, 1, 0};
    match.instances = scene::stadium(files, assets, "st002").instances;
    const scene::Wardrobe wardrobe(assets);
    const auto his = rig.bend(anim::Pose{}, {}, 0);
    match.instances.push_back({scene::player(assets, rig, wardrobe, {.number = 10, .name = "ORIGINAL"}), his});
    // Camera and man moved over the pitch together: the same picture, for everything that is drawn where its bones are.
    const auto alone = [&](const scene::Point& place) {
      Scene one;
      one.camera.eye = {place.x + 3, 1.5f, place.z - 2}, one.camera.target = {place.x, 1, place.z};
      one.instances = {{match.instances.back().model, rig.bend(anim::Pose{}, place, 0)}};
      return platform::scene_picture(device, one, 320, 180);
    };
    const auto here = alone({}), there = alone({32, 0, -16});
    size_t his_points = 0, moved = 0;
    for (size_t i = 0; i < here.size(); i += 4) {
      his_points += std::abs(here[i] - here[0]) + std::abs(here[i + 1] - here[1]) > 40;
      moved += std::abs(here[i] - there[i]) + std::abs(here[i + 1] - there[i + 1]) > 40;
    }
    std::printf("he covers %zu points; %zu differ when he stands elsewhere\n", his_points, moved);
    CHECK(his_points > 2000 && moved < his_points / 10);  // the edges of his shadow fall otherwise on its picture
    platform::SceneRenderer renderer(device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM);
    const auto first = std::chrono::steady_clock::now();
    const auto picture = [&] { return platform::gpu::picture_of(device, 640, 360, [&](SDL_GPUCommandBuffer* c, SDL_GPUTexture* t) { renderer.draw(c, match, t, 640, 360); }); };
    const auto with = picture();
    std::printf("the first picture after %.1f s\n", std::chrono::duration<double>(std::chrono::steady_clock::now() - first).count());
    for (const auto& [technique, why] : renderer.stood_in()) std::printf("  not with the original's shader: %s (%s)\n", technique.c_str(), why.c_str());
    match.instances.back().model = scene::player(assets, rig, wardrobe, {});
    const auto without = picture();
    size_t changed = 0;
    for (size_t i = 0; i < with.size(); i += 4) changed += std::abs(with[i] - without[i]) + std::abs(with[i + 1] - without[i + 1]) + std::abs(with[i + 2] - without[i + 2]) > 60;
    std::printf("%zu points show what is printed on him\n", changed);
    CHECK(changed > 100 && changed < 5000);
    for (const auto& [w, h] : {std::pair{1280u, 720u}, {2560u, 1440u}}) {
      const auto one = [&] { return platform::gpu::picture_of(device, w, h, [&, w = w, h = h](SDL_GPUCommandBuffer* c, SDL_GPUTexture* t) { renderer.draw(c, match, t, w, h); }); };
      one();
      const auto begin = std::chrono::steady_clock::now();
      for (int i = 0; i < 100; ++i) one();
      std::printf("%u x %u: %.2f ms a picture, one after the other and fetched back\n", w, h, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - begin).count() / 100);
    }
  }
  SDL_DestroyGPUDevice(device);
  SDL_Quit();
  std::printf("%s\n", failures ? "scene_renderer: failed" : "scene_renderer: ok");
  return failures != 0;
}
