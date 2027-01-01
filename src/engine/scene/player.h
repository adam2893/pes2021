// A player of the original: his parts put together, and his bones moved by the pose of a clip.
#pragma once
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "formats/anim/clip.h"
#include "formats/skl/skl.h"
#include "scene/assets.h"

namespace pes::scene {

// Carries the 20 joints of a clip over to the 175 bones of the original's body (docs/formats/fmdl.md, "skl").
// The bones the clips turn are exact. How the helper bones follow (elbows, shoulders, hems) is not read yet: each goes with the bones beside it (placeholder PH-G3).
class Rig {
 public:
  explicit Rig(Assets& assets);  // throws when a file is missing or not as expected

  const skl::Skeleton& skeleton() const { return body_; }
  const anim::Skeleton& joints() const { return joints_; }
  int bone_of_joint(size_t joint) const { return bone_of_joint_[joint]; }  // -1 for the root, which no model has

  // One matrix for each bone of the body: from the space of the model to the pitch. `facing` in degrees, from z towards x.
  std::vector<Affine> bend(const anim::Pose& pose, const Point& at, float facing) const;

 private:
  struct Helper { int bone = -1; size_t on = 0, next = 0; float share = 0; };  // goes with joint `on`, and by `share` with `next`, around the place of `next`
  skl::Skeleton body_;
  anim::Skeleton joints_;
  std::array<int, anim::kBones> bone_of_joint_{};
  std::array<Affine, anim::kBones> to_joint_{};  // from the space of the model to the joint's own axes
  std::vector<Helper> helpers_;
};

struct Look {
  std::string kit = "u0101p1";  // name of its texture
  int skin = 3;                 // 1 to 6
  int face = 7511;              // folder of a player's own face
  std::string boots = "k1071";
  std::string socks = "long";   // long, middle or short: his legs come in the same lengths, so that no skin lies under the socks
};
// His parts as one model over the bones of the rig. Which parts belong to which player and kit is not read yet: always the same ones (placeholder PH-G4).
std::shared_ptr<const Model> player(Assets& assets, const Rig& rig, const Look& look);

}  // namespace pes::scene
