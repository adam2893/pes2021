// Data test of the original player on the original pitch (env PES_DATA = the Data folder; skips with 77 if unset). In every clip of the game the 19 joints of the
// drawn body lie within 1 mm of the joints of the match engine's pose; the body at rest is the original's own; nothing tears.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "anim/animation_data.h"
#include "pc/exe_tables.h"
#include "scene/player.h"
#include "scene/stadium.h"

using namespace pes;
using scene::Point;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static float way(const Point& a, const Point& b) { return std::sqrt((a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z)); }
static Point place_of(const scene::Affine& a) { return {a[0][3], a[1][3], a[2][3]}; }
static Point bent(const fmdl::Vertex& v, const scene::Part& part, const std::vector<scene::Affine>& bones) {
  Point sum{0, 0, 0};
  for (size_t k = 0; k < 4; ++k) {
    const Point p = scene::moved(bones[part.bones.empty() ? 0 : part.bones[v.bones[k]]], {v.at[0], v.at[1], v.at[2]});
    const float w = float(v.weights[k]) / 255;
    sum.x += p.x * w, sum.y += p.y * w, sum.z += p.z * w;
  }
  return sum;
}

int main() {
  const char* game = std::getenv("PES_DATA");
  if (!game) { std::printf("PES_DATA not set: skipped\n"); return 77; }
  vfs::Vfs files;
  files.mount_game(game);
  scene::Assets assets(files);
  const scene::Rig rig(assets);
  const auto model = scene::player(assets, rig, scene::Wardrobe(assets), {.number = 10, .name = "ORIGINAL"});
  {  // what each wears, as the rows of the original's files have it; and that all of it can be put together
    const auto of = [&](uint32_t player) { return scene::appearance_of(assets, player); };
    const scene::Appearance usual = of(811), low = of(4928), tucked = of(557), keeper = of(3272), nobody = of(0);
    CHECK(usual.long_sleeves == false && !usual.tucked && usual.socks == "middle" && usual.boots == "k1051" && usual.gloves == "g001");
    CHECK(low.socks == "short" && low.boots == "k0063" && !low.long_sleeves);
    CHECK(tucked.tucked && tucked.boots == "k0052");
    CHECK(keeper.long_sleeves == true && keeper.boots == "k2071" && keeper.gloves == "g901");
    CHECK(nobody.boots == "k0062" && nobody.gloves == "g001" && !nobody.tucked && !nobody.long_sleeves);
    const scene::Wardrobe wardrobe(assets);
    for (const auto& who : {usual, low, tucked, keeper, nobody, of(1664)}) {
      const scene::Look bare{.long_sleeves = who.long_sleeves.value_or(false), .tucked = who.tucked, .boots = who.boots, .socks = who.socks};
      scene::Look gloved = bare;
      gloved.gloves = who.gloves;
      const auto with = scene::player(assets, rig, wardrobe, gloved), without = scene::player(assets, rig, wardrobe, bare);
      CHECK(with->parts.size() == without->parts.size() - 2 + 4);  // in place of each hand (one mesh, as its second is mud and left out) a glove of two
      const auto painted = [](const scene::Model& m) { return std::ranges::count_if(m.parts, [](const scene::Part& p) { return p.surface.base() != nullptr; }); };
      CHECK(painted(*with) == painted(*without) + 2);
    }
  }
  const auto ground = scene::stadium(files, assets, "st048");
  CHECK(rig.skeleton().bones.size() == 175);
  CHECK(model->bones == rig.bones() && rig.bones() == 175 + 2 * 20 + 35);  // and both hands
  size_t unpainted = 0;
  for (const auto& m : {model, ground.instances.at(0).model}) for (const auto& p : m->parts) {
    if (p.surface.base() || p.surface.picture("Mask_Tex_LIN") || p.surface.material.technique == "pes3DDC_Adjust_100") continue;  // the last changes what is under it, without a picture
    ++unpainted;
    std::printf("no picture: %s\n", p.surface.material.technique.c_str());
  }
  CHECK(unpainted == 0);
  std::printf("player: %zu parts, %zu vertices, %zu triangles; pitch: %zu parts, %zu triangles\n", model->parts.size(), model->vertices.size(), model->indices.size() / 3, ground.instances[0].model->parts.size(),
              ground.instances[0].model->indices.size() / 3);
  for (const auto& p : model->parts) {
    const auto& s = p.surface;
    std::printf("  %-28s %6u triangles, %2zu bones, layer %d%s%s\n", s.material.technique.c_str(), p.count / 3, p.bones.size(), int(s.shading.layer), s.cut_out ? ", cut" : "", s.shading.program ? "" : ", NO SHADER");
    CHECK(s.shading.program);
  }

  const auto data = anim::load_animation_data(files, platform::read_clip_names(std::string(game) + "/../PES2021.exe"));
  const auto& rest = rig.skeleton().bones;
  float worst = 0, longest = 0;
  size_t poses = 0;
  const Point at{10, 5, -4};  // in the air: near the ground soles are lifted out of it (player_joints_golden)
  const float facing = 35;
  const scene::Affine stands = scene::affine({0, std::sin(facing * 0.00872664626f), 0, std::cos(facing * 0.00872664626f)}, at);
  for (size_t c = 0; c < data.clips.size(); ++c) {
    for (const int frame : {0, data.clips[c].frames / 2, data.clips[c].frames}) {
      const anim::Pose pose = data.clips[c].pose_at(float(frame));
      const auto joints = anim::joints_of(pose, data.skeleton);
      const auto bones = rig.bend(pose, at, facing);
      for (size_t j = 1; j < anim::kBones; ++j) {
        const size_t b = size_t(rig.bone_of_joint(j));
        worst = std::max(worst, way(scene::moved(bones[b], place_of(rest[b].rest)), scene::moved(stands, joints[j].at)));
      }
      ++poses;
      // An edge of the drawn body never becomes longer than a hand: no part is left behind. Of every 40th clip, as each has 40,000 edges.
      if (c % 40 == 0 && frame == data.clips[c].frames / 2)
        for (const auto& part : model->parts) for (size_t i = part.first; i < part.first + part.count; i += 3) {
          const Point p = bent(model->vertices[model->indices[i]], part, bones), q = bent(model->vertices[model->indices[i + 1]], part, bones);
          CHECK(std::isfinite(p.x + p.y + p.z));
          longest = std::max(longest, way(p, q));
        }
    }
  }
  std::printf("%zu clips, %zu poses: joints at most %.4f mm off; longest edge %.1f cm\n", data.clips.size(), poses, double(worst) * 1000, double(longest) * 100);
  CHECK(data.clips.size() > 4000);
  CHECK(worst < 0.001f);
  CHECK(longest < 0.2f);
  return failures != 0;
}
