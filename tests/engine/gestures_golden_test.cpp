// The game's own tables and clips of fingers, against counts read once from its files. Needs PES_DATA; 77 without.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "formats/anim/part_clip.h"
#include "formats/fpk/fpk.h"
#include "scene/gestures.h"
#include "vfs/vfs.h"

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
using namespace pes;

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data) return std::puts("skipped: needs PES_DATA"), 77;
  vfs::Vfs files;
  files.mount_game(data);
  const auto table = [&](const char* name) { return fpk::plain(files.read(std::string("common/anime/FHSequence/bin/") + name + ".bin")); };
  const auto adds = table("Faceadd"), faces = table("Facebase"), left = table("Handlbase"), right = table("Handrbase"), hits = table("Hitframes"), about = table("Sequenceinfo");
  const scene::Sequences all({adds, faces, left, right, hits, about});
  CHECK(all.others().size() == 216);
  size_t listed = 0, lines = 0, out_of_order = 0;
  const auto count = [&](const scene::Sequences::Sequence& s) {
    lines += s.left.size() + s.right.size() + s.faces.size() + s.face_adds.size();
    for (const auto* part : {&s.left, &s.right, &s.faces})
      for (size_t i = 0; i < part->size(); ++i) {
        const auto& l = (*part)[i];
        CHECK(l.clip < (part == &s.faces ? 166 : 162));
        if (l.last < l.first || (i > 0 && l.first < (*part)[i - 1].first)) ++out_of_order;
      }
    for (const auto& l : s.face_adds) CHECK(l.clip < 15);
  };
  for (int i = 0; i < 4389; ++i) if (const auto* s = all.of(i)) ++listed, count(*s);
  for (const auto& s : all.others()) count(s);
  CHECK(listed == 3639 && lines == 9524 + 9887 + 5431 + 306);
  std::printf("%zu body clips, %zu lines, %zu out of order\n", listed, lines, out_of_order);

  const std::string folder = "common/anime/FoxAnim/Hand/";
  const auto hand = anim::read_part_skeleton(fpk::plain(files.read(folder + "CharacterAssets/hand_anim_skel.ask")));
  CHECK(hand.bones.size() == 20 && hand.bones[0].name == "skh_hand_l" && hand.bones[1].on == 0);
  const auto rig = anim::read_part_rig(fpk::plain(files.read(folder + "CharacterAssets/pes_human_hand_141203.frig")), hand.bones.size());
  for (size_t b = 1; b < hand.bones.size(); ++b) CHECK(rig.bones[b].turn == int(b) + 3 && rig.bones[b].place == -1);
  const auto fist = anim::read_part_clip(fpk::plain(files.read(folder + "Animations/nigiri.gani")), rig);
  CHECK(fist.frames == 1 && fist.bones.size() == 20);
  float bent = 0;
  for (const auto& b : fist.bones) bent = std::max(bent, 2 * std::acos(std::min(1.0f, std::abs(anim::value_at(b.turn, 0).w))));
  CHECK(bent > 1);  // more than 57 degrees somewhere

  const std::string face_folder = "common/anime/FoxAnim/Face/CharacterAssets/";
  const auto face = anim::read_part_skeleton(fpk::plain(files.read(face_folder + "face_anim_skel.ask")));
  const auto face_rig = anim::read_part_rig(fpk::plain(files.read(face_folder + "face_skel.frig")), face.bones.size());
  CHECK(face.bones.size() == 31 && face_rig.bones[1].turn == 4 && face_rig.bones[1].place == -1 && face_rig.bones[2].place == 6);
  if (failures == 0) std::puts("gestures of the game: ok");
  return failures != 0;
}
