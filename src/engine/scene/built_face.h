// The face of a player who has no model of his own, as the original builds it: one common model, whose points a choice of parts and 76 values from the
// table of appearances move.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "formats/montage/montage.h"
#include "scene/built_head.h"
#include "scene/painted_kit.h"

namespace pes::scene {

// The files of a face below face/montage: the skin's shape and the seven parts, in the order in which they go over each other.
std::array<std::string, 8> face_files(AppearanceRow);

inline constexpr size_t kFaceValues = 76;
struct FaceValues {
  std::array<float, kFaceValues> value{};  // each the place or the size of one bone along one axis
  std::array<bool, kFaceValues> set{};     // what is not set stays as the common face has it
  float scale = 1, lift = 0;               // of the whole face
};
FaceValues face_values(AppearanceRow);  // as at 0x141ADA240

struct FacePoint {
  montage::Vec3 at{}, normal{};
  std::array<float, 4> tangent{};
};
// What all built faces share.
struct FaceKit {
  montage::Skull skull;
  std::vector<montage::Stand> stands;  // resetFaceData.bin
  std::vector<montage::PartList> lists;   // parts.bin
  std::vector<montage::PartList> places;  // facebonepoint.bin
};
constexpr std::array<const char*, 9> kBuiltLips{"skf_lip_t_c", "skf_lip_b_c", "skf_lip_volume", "skf_lip_t_l", "skf_lip_b_l", "skf_lip_s_l", "skf_lip_t_r", "skf_lip_b_r", "skf_lip_s_r"};
// All ways are in metres along the axes of the model.
struct BuiltFace {
  std::vector<FacePoint> points;
  montage::Vec3 left_eye{}, right_eye{};  // how far each eyeball moves from its place in the common face
  float eye_size = 1;
  montage::Vec3 mouth{};                  // how far the model of the mouth moves
  std::array<montage::Vec3, kBuiltLips.size()> lips{};  // how far the bones that move the lips go; no other bone of the face leaves its place
  std::array<float, 4> lids{25, 25, -5, -5};            // turn of the open lids in degrees: above left and right, below left and right
};
// `points` are the common model's in the order of its meshes, `surfaces` what face_files names. As at 0x141991260.
BuiltFace build_face(std::span<const FacePoint> points, const FaceKit& kit, std::span<const montage::Surface* const, 8> surfaces, const FaceValues& values);

// One picture of those that lie over each other on a built face, by its name below face/montage.
struct FaceLayer {
  std::string file;
  uint8_t opacity = 255;
  bool tinted = false;                    // a grey picture of hair, which `colour` darkens or brightens
  std::array<uint8_t, 3> colour{};        // red, green, blue
  int times = 1;                          // drawn so often
  bool operator==(const FaceLayer&) const = default;
};
// From the skin up to the beard, as at 0x141AD73B0. Not every number has a picture: what is missing is passed over, as in the original.
std::vector<FaceLayer> face_layers(AppearanceRow);
std::string face_normals(AppearanceRow);      // the same skin's picture of the surface, which the original takes as it is
// 512 x 512. `file` gives a picture by its name, null when there is none; throws without the skin. The original packs the result into blocks (BC3), ours stays as painted.
Picture painted_face(std::span<const FaceLayer> layers, const PatternFile& file);

}  // namespace pes::scene
