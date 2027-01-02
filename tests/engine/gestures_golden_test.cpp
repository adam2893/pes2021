// The game's own tables and clips of fingers, against counts read once from its files. Needs PES_DATA; 77 without.
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "formats/anim/part_clip.h"
#include "formats/fpk/fpk.h"
#include "scene/faces.h"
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
  // The clip of a blink has the upper lids open at its start and shut where the original always shows it.
  const auto blink = anim::read_part_clip(fpk::plain(files.read("common/anime/FoxAnim/Face/Animations/Add/add_eyeblink_single.gani")), face_rig);
  const auto degrees = [&](float frame) { const auto q = anim::value_at(blink.bones[15].turn, frame); return 2 * std::atan2(q.z, q.w) * 57.29578f; };
  CHECK(face.bones[15].name == "skf_eyelid_t_l" && std::abs(degrees(0) - 25) < 0.1f && std::abs(degrees(3)) < 0.3f);
  const auto eyes = anim::read_mask_parts(fpk::plain(files.read(face_folder + "face_skel.frig")), "Eye");
  CHECK(eyes.size() == 32 && eyes[size_t(face_rig.bones[15].part)] == 1 && eyes[size_t(face_rig.bones[1].part)] == 0);

  // His face: 25 degrees is where the models have the lids, and a face at rest moves nothing but the eyes to where his own are.
  scene::Assets assets(files);
  const scene::Rig rig_of_all(assets);
  const int lid = rig_of_all.find("skf_eyelid_t_l") - int(rig_of_all.first_of_face());
  const auto& open = rig_of_all.face().bones.at(size_t(lid)).turn;
  CHECK(rig_of_all.face().bones.size() == 35 && std::abs(2 * std::atan2(open.z, open.w) * 57.29578f - 25) < 0.3f);
  const scene::FaceShape shape = scene::face_shape_of(assets, 7511);
  CHECK(shape.moved.size() == 33 && shape.eyes.x > 0.9f && shape.eyes.x < 1.2f && shape.lids[0] > 15 && shape.lids[2] < 0);
  const scene::Point& jaw = shape.moved[28];  // the mouth goes with the jaw: up, back and aside in the one, aside, up and forward in the other
  CHECK(std::abs(jaw.x - shape.mouth.y) < 1e-3f && std::abs(jaw.y + shape.mouth.z) < 1e-3f && std::abs(jaw.z + shape.mouth.x) < 1e-3f);
  if (failures == 0) std::puts("gestures of the game: ok");
  return failures != 0;
}
