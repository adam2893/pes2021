// A player of the original: his parts put together, and his bones moved by the pose of a clip.
#pragma once
#include <array>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "formats/anim/clip.h"
#include "formats/anim/part_clip.h"
#include "formats/kit/kit.h"
#include "formats/skl/skl.h"
#include "scene/assets.h"
#include "scene/body_build.h"
#include "scene/built_face.h"
#include "scene/helper_bones.h"
#include "scene/letters.h"

namespace pes::scene {

// Carries the 20 joints of a clip over to the 175 bones of the original's body (docs/formats/fmdl.md, "skl"), with the build of the player.
class Rig {
 public:
  explicit Rig(Assets& assets);  // throws when a file is missing or not as expected

  const skl::Skeleton& skeleton() const { return body_; }
  const anim::Skeleton& joints() const { return joints_; }
  // Behind the bones of the body come those of the fingers: the left hand's in the order of their skeleton, then the right hand's. Then those of the face: first the
  // ones that the clips move, in the order of their skeleton, then four more (kMoreOfFace). Places and turns are in the axes of the head, as in the models, of a face without a shape.
  const anim::PartSkeleton& hand() const { return hand_; }
  const anim::PartSkeleton& face() const { return face_; }
  size_t bones() const { return first_of_face() + face_.bones.size(); }
  size_t first_of_face() const { return body_.bones.size() + 2 * hand_.bones.size(); }
  size_t first_of_hand(bool right) const { return body_.bones.size() + (right ? hand_.bones.size() : 0); }
  int find(std::string_view name) const;  // among all of them; -1: none
  int bone_of_joint(size_t joint) const { return bone_of_joint_[joint]; }  // -1 for the root, which no model has

  using Joints = std::array<anim::Joint, anim::kBones>;
  // Every bone as he stands at his own place, before his size. A figure that carries places his joints anew, from the hips on; without one they stay where they
  // are given. Soles that would be below `ground` are lifted towards it by bending the leg, as the original does when it draws.
  std::vector<Stance> stand(const Joints& joints, const Figure& figure = {}, float ground = 0) const;
  // One matrix for each bone: from the space of the model to the pitch, fingers and face as at rest (hands.h and faces.h move them). `facing` in degrees, from z towards x.
  std::vector<Affine> bend(const Joints& joints, const Point& at, float facing, const Figure& figure = {}) const;
  std::vector<Affine> bend(const anim::Pose& pose, const Point& at, float facing) const { return bend(anim::joints_of(pose, joints_), at, facing); }

 private:
  void lift(std::span<Stance> bones, const Figure& figure, float ground, bool right) const;

  skl::Skeleton body_;
  HelperBones helpers_;
  anim::Skeleton joints_;
  anim::PartSkeleton hand_, face_;
  std::array<int, anim::kBones> bone_of_joint_{};
  std::array<anim::Joint, anim::kBones> rest_{};  // place on the joint before, in that one's axes; turn in the space of the model
};

// How a player looks and what he wears, from the original's table of appearances and its lists of boots and gloves.
struct Appearance {
  int skin = 3;  // colour, 1 to 6
  std::array<float, kSliders> sliders{};
  std::optional<bool> long_sleeves;  // none: as the season asks
  bool tucked = false;
  std::string socks = "middle", boots = "k0062", gloves = "g001";  // gloves are for goalkeepers only
  int eyes = 0;                                                    // their colour, 0 to 10
  std::optional<std::array<uint32_t, 14>> row;                     // as the table has it, without the number: what a face without a model of its own is built from
};
Appearance appearance_of(Assets& assets, uint32_t player);  // as above for somebody who is not in it

// The kits of the game, with what is needed to print on them and to build faces. Throws std::runtime_error when a file is missing.
class Wardrobe {
 public:
  explicit Wardrobe(Assets& assets);
  const kit::Records& records() const { return records_; }
  const Letters& letters() const { return letters_; }
  const FaceKit& faces() const { return faces_; }

 private:
  kit::Records records_;
  Letters letters_;
  FaceKit faces_;
};

struct Look {
  uint32_t team = 101;
  std::string kit = "1st";      // 1st, 2nd, 3rd, GK1st
  int number = 0;               // 0: none
  std::string name;             // as it is on his shirt; empty: none
  bool long_sleeves = false, tucked = false;
  int skin = 1;                 // 1 to 6; as appearance_of says for this face
  int face = 7511;              // folder of a player's own face
  std::optional<std::array<uint32_t, 14>> built;  // instead of it: a face put together from this row of the table of appearances
  int eyes = 0;                 // colour, 0 to 10
  std::string boots = "k1071", gloves;  // no gloves: bare hands
  std::string socks = "long";   // long, middle or short: his legs come in the same lengths, so that no skin lies under the socks
};
// His parts as one model over the bones of the rig. Throws when the team has no such kit with textures of its own. Which of this belongs to
// which player: appearance_of.
// The face of a player without a model of his own, with what moves with it.
BuiltFace built_face(Assets& assets, const Wardrobe& wardrobe, AppearanceRow row);
std::shared_ptr<const Model> player(Assets& assets, const Rig& rig, const Wardrobe& wardrobe, const Look& look);

}  // namespace pes::scene
