// The face of a player who has no model of his own, as the original builds it: one common model, whose points a choice of parts and 76 values from the
// table of appearances move.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "formats/montage/montage.h"
#include "scene/painted_kit.h"

namespace pes::scene {

using Appearance = std::span<const uint32_t, 14>;  // the numbers behind a player's own in PlayerAppearance.bin

// The files of a face below face/montage: the skin's shape and the seven parts, in the order in which they go over each other.
std::array<std::string, 8> face_files(Appearance);

inline constexpr size_t kFaceValues = 76;
struct FaceValues {
  std::array<float, kFaceValues> value{};  // each the place or the size of one bone along one axis
  std::array<bool, kFaceValues> set{};     // what is not set stays as the common face has it
  float scale = 1, lift = 0;               // of the whole face
};
FaceValues face_values(Appearance);  // as at 0x141ADA240

struct FacePoint {
  montage::Vec3 at{}, normal{};
  std::array<float, 4> tangent{};
};
// What all built faces share.
struct FaceKit {
  montage::Skull skull;
  std::vector<montage::Stand> stands;  // resetFaceData.bin
  std::vector<montage::PartList> lists;  // parts.bin
};
struct BuiltFace {
  std::vector<FacePoint> points;
  montage::Vec3 left_eye{}, right_eye{};  // how far each eyeball moves from its place in the common face
  float eye_size = 1;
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
std::vector<FaceLayer> face_layers(Appearance);
std::string face_normals(Appearance);      // the same skin's picture of the surface, which the original takes as it is
// 512 x 512. `file` gives a picture by its name, null when there is none; throws without the skin. The original packs the result into blocks (BC3), ours stays as painted.
Picture painted_face(std::span<const FaceLayer> layers, const PatternFile& file);

}  // namespace pes::scene
