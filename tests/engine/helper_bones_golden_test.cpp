// The rules of the helper bones against the original's own code, run in the emulation oracle on the same poses (src/tools/oracle/spec_helper_bones.py writes them).
// Needs PES_DATA and $PES_PRIVATE/gfx-scope/helpers/oracle.bin; 77 without.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "scene/assets.h"
#include "scene/helper_bones.h"
#include "scene/scene.h"

using namespace pes;

int main(int argc, char**) {
  const char *data = std::getenv("PES_DATA"), *own = std::getenv("PES_PRIVATE");
  const std::filesystem::path file = own ? std::filesystem::path(own) / "gfx-scope/helpers/oracle.bin" : "";
  if (!data || !own || !std::filesystem::exists(file)) return std::puts("skipped: needs PES_DATA and the poses from the oracle"), 77;
  std::ifstream in(file, std::ios::binary);
  const std::vector<char> bytes{std::istreambuf_iterator<char>(in), {}};
  uint32_t count = 0, poses = 0;
  std::memcpy(&count, &bytes.at(0), 4), std::memcpy(&poses, &bytes.at(4), 4);
  constexpr size_t kRow = 25;
  if (bytes.size() != 8 + size_t(count) * poses * kRow * 4) return std::puts("the file of poses has another size than it says"), 1;
  std::vector<float> numbers(size_t(count) * poses * kRow);
  std::memcpy(numbers.data(), &bytes[8], numbers.size() * 4);

  vfs::Vfs files;
  files.mount_game(data);
  scene::Assets assets(files);
  const auto common = assets.package("Asset/model/character/#Win/common_package.fpk");
  const skl::Skeleton body = skl::parse(common->bytes(*common->find("body.skl")));
  if (body.bones.size() != count) return std::puts("another skeleton than the oracle had"), 1;
  const scene::HelperBones helpers(body);

  // By bone: the worst difference of scale, of the turn (of the matrix without scale) and of the place in metres, and how many poses are off.
  struct Off { float scale = 0, turn = 0, at = 0; uint32_t poses = 0, first = 0; };
  std::vector<Off> off(count);
  for (uint32_t k = 0; k < poses; ++k) {
    const float* row = &numbers[size_t(k) * count * kRow];
    std::vector<scene::Stance> bones(count);
    std::vector<anim::Point> grow(count);
    for (size_t b = 0; b < count; ++b) {
      const float* f = row + b * kRow;
      bones[b] = {{f[0], f[1], f[2]}, {f[4], f[5], f[6], f[7]}, {f[8], f[9], f[10]}};
      grow[b] = {f[12], f[13], f[14]};
    }
    helpers.follow(bones, grow);
    for (size_t b = 0; b < count; ++b) {
      const float* f = row + b * kRow + 15;
      const scene::Affine ours = scene::affine(bones[b].turn, {}), theirs = scene::affine({f[3], f[4], f[5], f[6]}, {});
      float turn = 0;
      for (size_t i = 0; i < 3; ++i) for (size_t j = 0; j < 3; ++j) turn = std::max(turn, std::fabs(ours[i][j] - theirs[i][j]));
      const float scale = std::max({std::fabs(bones[b].scale.x - f[0]), std::fabs(bones[b].scale.y - f[1]), std::fabs(bones[b].scale.z - f[2])});
      const float at = std::max({std::fabs(bones[b].at.x - f[7]), std::fabs(bones[b].at.y - f[8]), std::fabs(bones[b].at.z - f[9])});
      Off& o = off[b];
      o.scale = std::max(o.scale, scale), o.turn = std::max(o.turn, turn), o.at = std::max(o.at, at);
      if (!(scale <= 1e-3f && turn <= 2e-3f && at <= 2e-4f) && ++o.poses == 1) o.first = k;
    }
  }
  uint32_t wrong = 0, compared = 0;
  Off all;
  for (size_t b = 0; b < count; ++b) {
    compared += poses, wrong += off[b].poses;
    all.scale = std::max(all.scale, off[b].scale), all.turn = std::max(all.turn, off[b].turn), all.at = std::max(all.at, off[b].at);
    if (off[b].poses || argc > 1) std::printf("%-28s scale %.5f turn %.5f at %.5f  %u poses off, first %u\n", body.bones[b].name.c_str(), off[b].scale, off[b].turn, off[b].at, off[b].poses, off[b].first);
  }
  std::printf("%u bones in poses compared, %u off; worst scale %.5f turn %.5f place %.5f m\n", compared, wrong, all.scale, all.turn, all.at);
  return wrong > 0;
}
