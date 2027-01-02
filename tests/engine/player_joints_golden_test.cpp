// The build of a player, the places of his joints and the lifting of his soles against the original's own code, run in the emulation oracle on the same poses
// (src/tools/oracle/spec_player_joints.py writes them). Needs PES_DATA and $PES_PRIVATE/gfx-scope/helpers/joints.bin; 77 without.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <vector>

#include "scene/player.h"

using namespace pes;

int main(int argc, char**) {
  const char *data = std::getenv("PES_DATA"), *own = std::getenv("PES_PRIVATE");
  const std::filesystem::path file = own ? std::filesystem::path(own) / "gfx-scope/helpers/joints.bin" : "";
  if (!data || !own || !std::filesystem::exists(file)) return std::puts("skipped: needs PES_DATA and the poses from the oracle"), 77;
  std::ifstream in(file, std::ios::binary);
  const std::vector<char> bytes{std::istreambuf_iterator<char>(in), {}};
  uint32_t count = 0, poses = 0;
  std::memcpy(&count, &bytes.at(0), 4), std::memcpy(&poses, &bytes.at(4), 4);
  const size_t row = 2 + 14 + 19 * 4 + 3 + 2 + 19 * 7 + size_t(count) * 9;
  if (bytes.size() != 8 + row * poses * 4) return std::puts("the file of poses has another size than it says"), 1;
  std::vector<float> numbers(row * poses);
  std::memcpy(numbers.data(), &bytes[8], numbers.size() * 4);

  vfs::Vfs files;
  files.mount_game(data);
  scene::Assets assets(files);
  const scene::Rig rig(assets);
  if (rig.skeleton().bones.size() != count) return std::puts("another skeleton than the oracle had"), 1;
  // How each joint is turned against the axes of the clips: what the rig makes of a pose without turns.
  scene::Rig::Joints joints{};
  const auto axes = rig.stand(joints, {}, -10);

  float weight = 0, size = 0, scale = 0, turn = 0, at = 0;
  size_t lifted = 0;
  for (uint32_t k = 0; k < poses; ++k) {
    const float* f = &numbers[row * k];
    scene::Build build{f[0], scene::weight_for(f[0], f[1]), {}};
    std::copy_n(f + 2, 14, build.sliders.begin());
    const scene::Figure figure = scene::figure_of(build, rig.skeleton());
    const float *turns = f + 16, *hips = turns + 76, *out = hips + 3, *sizes = out + 2 + 133;
    weight = std::max(weight, std::fabs(build.weight - out[0])), size = std::max(size, std::fabs(figure.size - out[1]));
    for (size_t j = 1; j < anim::kBones; ++j) {
      const float* q = turns + 4 * (j - 1);
      joints[j].turned = anim::after(anim::Rotation{q[0], q[1], q[2], q[3]}, anim::inverse(axes[size_t(rig.bone_of_joint(j))].turn));
    }
    joints[anim::kPelvis].at = {hips[0] / figure.size, hips[1] / figure.size, hips[2] / figure.size};  // the original has the hips in metres and the rest already in his size
    const anim::Point& below = rig.joints()[anim::kPelvis].at;  // the belly hangs on the root, too, and lies in it
    joints[anim::kBelly].at = {(hips[0] - below.x) / figure.size, (hips[1] - below.y) / figure.size, (hips[2] - below.z) / figure.size};
    const auto stood = rig.stand(joints, figure);
    bool bent = false;
    for (size_t j = 1; j < anim::kBones; ++j) {
      const size_t b = size_t(rig.bone_of_joint(j));
      const float* g = out + 2 + 7 * (j - 1);
      const scene::Affine ours = scene::affine(stood[b].turn, {}), theirs = scene::affine({g[0], g[1], g[2], g[3]}, {});
      float off = 0;
      for (size_t i = 0; i < 3; ++i) for (size_t c = 0; c < 3; ++c) off = std::max(off, std::fabs(ours[i][c] - theirs[i][c]));
      const float way = std::max({std::fabs(stood[b].at.x * figure.size - g[4]), std::fabs(stood[b].at.y * figure.size - g[5]), std::fabs(stood[b].at.z * figure.size - g[6])});
      if (argc > 1 && (off > 2e-3f || way > 5e-4f)) std::printf("pose %u joint %zu: turn %.4f place %.4f\n", k, j, double(off), double(way));
      turn = std::max(turn, off), at = std::max(at, way);
      bent |= std::fabs(g[0] - turns[4 * (j - 1)]) + std::fabs(g[1] - turns[4 * (j - 1) + 1]) > 1e-3f;
    }
    lifted += bent;
    for (size_t b = 0; b < count; ++b) {
      bool joint = false;
      for (size_t j = 1; j < anim::kBones; ++j) joint |= rig.bone_of_joint(j) == int(b);
      const float whole = joint ? figure.size : 1;  // here, too, the joints are in his size already
      const float* s = sizes + 9 * b;
      const anim::Point ours[] = {{figure.carries[b].x * whole, figure.carries[b].y * whole, figure.carries[b].z * whole}, figure.drawn[b], figure.grow[b]};
      for (size_t i = 0; i < 3; ++i) {
        const float off = std::max({std::fabs(ours[i].x - s[3 * i]), std::fabs(ours[i].y - s[3 * i + 1]), std::fabs(ours[i].z - s[3 * i + 2])});
        if (argc > 1 && off > 1e-5f) std::printf("pose %u bone %s list %zu: %.5f\n", k, rig.skeleton().bones[b].name.c_str(), i, double(off));
        scale = std::max(scale, off);
      }
    }
  }
  std::printf("%u players, in %zu a sole was lifted: weight %.6f, size %.6f, sizes of bones %.6f, turns %.5f, places %.4f mm at most off\n", poses, lifted, double(weight), double(size), double(scale), double(turn),
              double(at) * 1000);
  return weight < 1e-5f && size < 1e-5f && scale < 1e-5f && turn < 2e-3f && at < 5e-4f && lifted > poses / 10 && lifted < poses ? 0 : 1;
}
