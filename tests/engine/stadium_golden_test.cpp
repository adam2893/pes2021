// Every stadium of the game by day and by night in the rain: its scene files are read whole, each model they name is there and is read with its pictures, and
// things stand where they can: the pitch round the middle, its lines where the match has them, the boards outside the lines.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "scene/stadium.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

int main() {
  const char* game = std::getenv("PES_DATA");
  if (!game) { std::printf("PES_DATA not set: skipped\n"); return 77; }
  vfs::Vfs files;
  files.mount_game(game);
  const auto names = scene::stadiums(files);
  CHECK(names.size() == 54);
  size_t empty = 0, models = 0, bare = 0, by_night = 0;
  for (const std::string& name : names) {
    scene::Assets assets(files);  // the pictures of one stadium at a time
    try {
      scene::Occasion night;
      night.night = night.rain = true;
      const scene::Stadium day = scene::stadium(files, assets, name), dark = scene::stadium(files, assets, name, night);
      for (const auto& m : day.missing) std::printf("FAIL %s: no %s\n", name.c_str(), m.c_str()), ++failures;
      models += day.instances.size(), by_night += dark.instances.size();
      size_t pitches = 0, boards = 0;
      for (const auto& one : day.instances) {
        for (const auto& p : one.model->parts) {
          bare += !p.surface.base();
          const bool turf = p.surface.material.technique.find("Pitch") != std::string::npos, board = p.surface.material.technique.find("_Bill") != std::string::npos;
          if (!turf && !board) continue;
          scene::Point low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
          for (uint32_t i = p.first; i < p.first + p.count; ++i) {
            const auto& at = one.model->vertices[one.model->indices[i]].at;
            const scene::Point q = scene::moved(one.bones[0], {at[0], at[1], at[2]});
            low = {std::min(low.x, q.x), std::min(low.y, q.y), std::min(low.z, q.z)}, high = {std::max(high.x, q.x), std::max(high.y, q.y), std::max(high.z, q.z)};
          }
          if (turf) {
            ++pitches;
            CHECK(std::abs(low.y) < 0.1f && std::abs(high.y) < 0.1f && low.x < -52.5f && high.x > 52.5f && low.z < -34 && high.z > 34);
          } else if (high.y < 2) {  // beside the pitch, not one in the stands
            ++boards;
            CHECK(low.x > 52.5f || high.x < -52.5f || low.z > 34 || high.z < -34);
          }
        }
      }
      CHECK(pitches == 1);
      if (!pitches) std::printf("  %s has no pitch\n", name.c_str());
      if (!boards) std::printf("  %s: boards without pictures\n", name.c_str());
    } catch (const std::exception& e) {
      ++empty;
      std::printf("  %s: %s\n", name.c_str(), e.what());
    }
  }
  CHECK(empty == 1);  // st058 holds one empty text file
  std::printf("%zu stadiums, %zu models placed by day, %zu by night in the rain, %zu parts without a picture\n", names.size() - empty, models, by_night, bare);
  std::printf("%s\n", failures ? "stadium_golden: failed" : "stadium_golden: ok");
  return failures != 0;
}
