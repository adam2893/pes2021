// The light of every stadium: its tables of colours are there by day and by night, in both seasons. Two of them are, number for number, what the running game held in
// two captured pictures: a match by day and a repeated scene under floodlights (own material: $PES_PRIVATE/gfx-scope/helpers). So are all lamps of both pictures, the
// place of the sun and how bright boards and screens are.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <numbers>

#include "scene/sunlight.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

// The lamps that a captured picture was lit by, one in a line: whether six were drawn at once, colour and how far it reaches, place, how sharp its edge is, direction, how it
// falls off to the edge; and for those drawn alone the edge, the size, whether it shows a gloss, and from where it grows weaker. All of them have to be among ours.
static void lamps_as_captured(const std::string& list, scene::Assets& assets, const std::string& stadium, const scene::Occasion& when, size_t expected) {
  const auto file = scene::light_file(assets, stadium, when);
  CHECK(file);
  if (!file) return;
  const std::vector<scene::Lamp> ours = scene::lamps_of(*file, when);
  std::ifstream in(list);
  size_t count = 0, missing = 0;
  for (std::array<float, 17> l; [&] { for (float& v : l) in >> v; return bool(in); }(); ++count) {
    const auto near = [](float a, float b, float most) { return std::abs(a - b) <= most * std::max(1.0f, std::abs(b)); };
    const bool found = std::ranges::any_of(ours, [&](const scene::Lamp& o) {
      const bool same = near(o.colour[0], l[1], 1e-5f) && near(o.colour[1], l[2], 1e-5f) && near(o.colour[2], l[3], 1e-5f) && near(std::pow(o.reach, -4.0f) / l[4], 1, 1e-5f) &&
                        near(o.at.x, l[5], 1e-4f) && near(o.at.y, l[6], 1e-4f) && near(o.at.z, l[7], 1e-4f) && near(o.sharp, l[8], 1e-4f) && near(o.towards.x, l[9], 1e-4f) &&
                        near(o.towards.y, l[10], 1e-4f) && near(o.towards.z, l[11], 1e-4f) && o.mirrors == (l[15] == 1);
      return same && (l[0] == 1 ? o.reach > 80 : o.reach <= 80 && near(o.fall, l[12], 1e-5f) && near(o.edge, l[13], 1e-5f) && near(o.size, l[14], 1e-5f) && near(o.inner, l[16], 1e-5f));
    });
    missing += !found;
  }
  std::printf("%s: %zu captured lamps, %zu missing, %zu of ours burn\n", stadium.c_str(), count, missing, ours.size());
  CHECK(count == expected && missing == 0);
}

int main() {
  const char *game = std::getenv("PES_DATA"), *own = std::getenv("PES_PRIVATE");
  if (!game || !own) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  vfs::Vfs files;
  files.mount_game(game);
  const auto captured = [&](const char* name) {
    std::ifstream in(std::string(own) + "/gfx-scope/helpers/" + name, std::ios::binary);
    return std::vector<uint8_t>(std::istreambuf_iterator<char>(in), {});
  };
  const std::vector<uint8_t> by_day = captured("colours-183281.bin"), lamps = captured("colours-142802.bin");
  CHECK(by_day.size() == 33 * 33 * 33 * 8 && lamps.size() == by_day.size());
  size_t whole = 0, without = 0, day_same = 0;
  for (const std::string& name : scene::stadiums(files)) {
    scene::Assets assets(files);
    try { scene::stadium(files, assets, name); } catch (const std::exception&) { continue; }  // st058 holds one empty text file
    for (const bool night : {false, true}) for (const bool rain : {false, true}) for (const bool winter : {false, true}) {
      const auto f = scene::finish_of(assets, name, {.night = night, .rain = rain, .winter = winter});
      if (!f) { ++without; std::printf("  %s%s%s%s: no finish\n", name.c_str(), night ? " night" : "", rain ? " rain" : "", winter ? " winter" : ""); continue; }
      ++whole;
      CHECK(f->colours->width == 33 && f->colours->height == 33 && f->colours->depth == 33 && f->glow_from > 0 && f->glow > 0 && f->glow < 1);
      if (!rain && !night) day_same += f->colours->mips[0] == by_day;
    }
  }
  scene::Assets assets(files);
  scene::stadium(files, assets, "st002");
  const scene::Picture repeated = assets.picture(scene::texture_path("/Assets/pes16/model/bg/common/lut/", "lut_s_night_demo.ftex"));
  CHECK(repeated && repeated->mips[0] == lamps);
  const std::string own_files = std::string(own) + "/gfx-scope/helpers/";
  lamps_as_captured(own_files + "lamps_142802.txt", assets, "st002", {.night = true, .winter = true}, 16);
  scene::stadium(files, assets, "st084");
  lamps_as_captured(own_files + "lamps_183281.txt", assets, "st084", {}, 184);
  if (const auto light = scene::lighting_of(assets, "st084", {})) {
    CHECK(std::abs(light->to_sun.x - 0.4204f) < 1e-3f && std::abs(light->to_sun.y - 0.4622f) < 1e-3f && std::abs(light->to_sun.z - 0.7808f) < 1e-3f);
    CHECK(!light->on_pitch);
  } else CHECK(!"st084 without light");
  const auto dark = scene::lighting_of(assets, "st002", {.night = true, .winter = true});  // how much each of the four lamps counts where: the picture the captured match had
  CHECK(dark && dark->on_pitch && dark->on_pitch->share && dark->on_pitch->share->mips[0] == captured("share-142802.bin"));
  for (const auto& [name, night, boards, screens] : {std::tuple{"st084", false, 1100.0f, 2000.0f}, {"st002", true, 1000.0f, 2000.0f}}) {
    const auto file = scene::light_file(assets, name, {.night = night});
    const auto shine = file ? scene::shine_of(*file, {.night = night}) : std::nullopt;
    CHECK(shine && shine->boards == boards && shine->screens == screens);
  }
  std::printf("%zu finishes, %zu without; the captured table by day in %zu\n", whole, without, day_same);
  CHECK(whole == 53 * 8 - 6 && without == 6 && day_same == 96);  // by day st019 names no table, and st063, which has no file for rain
  std::printf("%s\n", failures ? "light_golden: failed" : "light_golden: ok");
  return failures != 0;
}
