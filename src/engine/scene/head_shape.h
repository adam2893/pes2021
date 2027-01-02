// The proportions of a head that is put together from parts: 27 places that a player's data give, as at 0x1419D85E0 and 0x1419D9FB0. They move the bones of
// the skull (formats/montage), and the skull moves the points of the face.
#pragma once
#include <array>
#include <span>
#include <string_view>

#include "formats/montage/montage.h"

namespace pes::scene {

inline constexpr size_t kHeadValues = 27, kHeadBones = 44;

struct HeadValues {
  std::array<std::array<float, 2>, kHeadValues> places{};  // right-left and height of a place of the face, in the program's order (kPlaceOfValue)
  float size = 1;                                          // of the whole head
  float longer = 0;                                        // stretches the face between mouth and brows, -1 to 1
  float eyeball = 1;                                       // size of an eyeball
  float eyes_apart = 0, eyes_up = 0;
  float nose_bridge = 1, lips = 0;                         // width of the one, height of the other; 0: as the places give it
};

// The bones in the program's order. The names say what each stands for, as its own table does (0x143516ED0).
enum HeadBone : size_t {
  kNoseMiddle, kBrowMiddle, kNeckBone, kNose, kLipR, kBrowOutR, kBrowInR, kCheekboneR, kCheekR, kJawR, kUpperLidInR, kLowerLidMiddleR, kUpperLidOutR, kLowerLidOutR,
  kLowerLidInR, kEyeOutR, kLip, kLipL, kBrowOutL, kBrowInL, kCheekboneL, kCheekL, kJawL, kUpperLidInL, kLowerLidMiddleL, kUpperLidOutL, kLowerLidOutL, kLowerLidInL,
  kEyeOutL, kEarBottomL, kEarBottomR, kEarTopL, kEarTopR, kEarlobeL, kEarlobeR, kEyeballL, kEyeballR, kLidBottomL, kLidBottomR, kLidTopL, kLidTopR, kMouthInside,
  kNoseL, kNoseR
};
std::string_view name_of(HeadBone);          // as in the files: bone_00 to bone_28, dsk_ear_b_l, ...
std::span<const int, kHeadBones> value_of_bones();  // the value that moves a bone; -1: none does

struct HeadShape {
  struct Bone {
    montage::Vec3 place{}, size{1, 1, 1};
  };
  std::array<Bone, kHeadBones> bones{};
  float wide = 1, against = 1;  // the head's width between the cheekbones against the usual one, and what brings it back
};
// `stands` is resetFaceData.bin, `deep` baseFaceData1.bin, which gives how far in front a bone stands. `middle`: as the original compares a head with another,
// around the middle between the eyes and without the changes of nose and lips.
HeadShape head_shape(const HeadValues& values, std::span<const montage::Stand> stands, std::span<const montage::Stand> deep, bool middle);

}  // namespace pes::scene
