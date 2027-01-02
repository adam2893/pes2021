// The helper bones of a player's body (dsk_*, pos_*, tip_*): no clip moves them; the original works them out in every frame from the twenty that are moved, so that
// shoulders, elbows, hips, sleeves and hems keep their shape. These are its own rules, one for each helper bone, in its own order.
// Evidence: read in the program (constraint classes of CharacterRig); each rule compared with the program's own code in the emulation oracle on random poses
// (src/tools/oracle/spec_helper_bones.py, tests/engine/helper_bones_golden_test.cpp), and with the bones of a captured match (docs/gfx/plan.md, G4).
// Not taken over: a small share that comes from how far some bones moved since the frame before. In the original a table says whether it holds; no writer of it was
// found, and the captured bones agree without it.
#pragma once
#include <array>
#include <span>
#include <string_view>
#include <vector>

#include "formats/anim/rotation.h"
#include "formats/skl/skl.h"

namespace pes::scene {

// Where a bone is: how wide along its own three axes, how it is turned, and its place.
struct Stance {
  anim::Point scale{1, 1, 1};
  anim::Rotation turn;
  anim::Point at;
};

class HelperBones {
 public:
  explicit HelperBones(const skl::Skeleton& body);  // throws std::runtime_error when a bone is missing

  // `bones`: one for each bone of the skeleton, in the space of the model, the man at his own place and looking along his own axis (some rules go by how the belly
  // leans against the upright, one by the height of the toes above the ground). In: the stance of the moved bones and the scale of all. Out: the helper bones.
  // `grow`: one more scale for each bone, which only what hangs on it takes (body_build.h); empty: none.
  void follow(std::span<Stance> bones, std::span<const anim::Point> grow = {}) const;

  const Stance& rest(size_t bone) const { return rest_[bone]; }
  int parent(size_t bone) const { return parent_[bone]; }

  struct Walk;
  struct Rule {
    void (*act)(Walk&, const Rule&, Stance& parent, Stance& own);  // null: it simply hangs on its parent
    int own, parent;
    bool right;
    int number;      // of the six pieces of a sleeve
    bool grown;      // takes the parent's extra scale too
    bool apart;      // scales along its own axes; else parent and own scale are laid over each other and may slant
    bool plain_turn; // laid over each other, but the turn taken from the turns alone
    Stance hangs;    // where it is against its parent at rest
  };

 private:
  friend struct Walk;
  struct Joints { int hip, belly, chest, neck, head; std::array<int, 2> shoulder, arm, forearm, hand, thigh, leg, foot, toe_tip; std::array<std::array<int, 6>, 2> sleeve_tip, arm_target; };
  std::vector<Stance> rest_;
  std::vector<int> parent_;
  std::vector<anim::Rotation> hangs_;  // turn at rest against the bone it hangs on
  Joints joints_{};
  std::vector<Rule> rules_;
};

}  // namespace pes::scene
