// Moves the face of a player as the clips of the original have it (common/anime/FoxAnim/Face), on the shape of his own face.
// Source: PES2021.exe 1.01.00 (0x141A76E70 shape of a face, 0x141A4CC20 places with it, 0x1423ADB30 layers over each other, 0x141EB7050 eyes that shut,
// 0x141A4B830 lids, 0x141A6D3E0 lip), and its files. Not read or not built yet: where the eyes look, the lids that follow them, the chin's fold (placeholder PH-G3).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "scene/gestures.h"
#include "scene/player.h"

namespace pes::scene {

// face_diff.bin of a player's face, little-endian: "FACE", u32 version (5, 6), three floats, six turns of the eyes in degrees (not used yet), four floats, three
// floats, u32 bones, u32 6, then for each bone the u32 way to three floats. Which bones: kShaped.
struct FaceShape {
  Point eyes{1, 1, 1};                          // their size
  std::array<float, 4> lids{25, 25, -5, -5};    // turn of the lids at which the eyes are open: above left and right, below left and right, degrees
  Point mouth;                                  // how far the mouth's model, the same for everybody, goes from its place; axes of the model
  std::vector<Point> moved;                     // how far each bone is from its common place, in the axes of the head, in the order of kShaped; empty: none
};
constexpr std::array<const char*, 33> kShaped{  // 0x142AAAE40
    "skf_brow_o_r", "skf_brow_i_r", "skf_brow_i_l", "skf_brow_o_l", "skf_orbicularisoculi_b_r", "skf_orbicularisoculi_b_l", "skf_eye_r", "skf_eye_l", "skf_eyelid_b_r", "skf_eyelid_b_l",
    "skf_eyelid_t_r", "skf_eyelid_t_l", "skf_glabella", "skf_nosewing_r", "skf_nosewing_l", "skf_cheek_r", "skf_nasolabialfold_t_r", "skf_nasolabialfold_t_l", "skf_cheek_l",
    "skf_cheek_s_r", "skf_cheek_s_l", "skf_lip_t_r", "skf_lip_s_r", "skf_lip_s_l", "skf_lip_t_l", "skf_nose", "skf_lip_t_c", "skf_lip_volume", "skf_jaw", "skf_lip_b_l",
    "skf_lip_b_r", "skf_doublechin", "skf_lip_b_c"};
FaceShape read_face_shape(std::span<const uint8_t> file);  // throws std::runtime_error on a file of another kind
// Of the face in the folder of that number. One without the file keeps the common places.
FaceShape face_shape_of(Assets& assets, int face);
// Of a face built from parts: only its eyes and its lips leave the common places (0x141A770F0).
FaceShape face_shape_of(const BuiltFace& face, const Rig& rig);

// What a lid's turn becomes for a player whose open eyes have it at `open` (FaceShape::lids), degrees.
float lid_of(float turn, float open, bool lower);

class Faces {
 public:
  // The names of the clips by number, as the game's program lists them. Throws when a file is missing or not as expected.
  Faces(Assets& assets, const Rig& rig, const std::vector<std::string>& names, const std::vector<std::string>& adds);

  // `bones`: as Rig::bend gives them. `shut`: how far his eyes are shut (Blink).
  void move(std::vector<Affine>& bones, const FaceShape& shape, const Layers& face, const Layers& adds, float shut) const;

 private:
  const Rig& rig_;
  std::vector<anim::PartClip> clips_, adds_;
  std::array<std::vector<float>, 4> masks_;            // share of each bone: all, eyes, mouth, lids
  std::array<size_t, kShaped.size()> shaped_{};        // bones of Rig::face
  std::array<size_t, 4> lids_{};                       // in the order of FaceShape::lids
  size_t eye_l_, eye_r_, lip_, lip_middle_, lip_end_l_, lip_end_r_;
};

}  // namespace pes::scene
