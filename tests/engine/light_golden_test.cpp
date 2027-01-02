// The light of every stadium: its tables of colours are there by day and by night, in both seasons. Two of them are, number for number, what the running game held in
// two captured pictures: a match by day and a repeated scene under floodlights (own material: $PES_PRIVATE/gfx-scope/helpers).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>

#include "scene/light.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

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
  std::printf("%zu finishes, %zu without; the captured table by day in %zu\n", whole, without, day_same);
  CHECK(whole == 53 * 8 - 6 && without == 6 && day_same == 96);  // by day st019 names no table, and st063, which has no file for rain
  std::printf("%s\n", failures ? "light_golden: failed" : "light_golden: ok");
  return failures != 0;
}
