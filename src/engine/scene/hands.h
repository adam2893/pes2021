// Bends the fingers of a player as the clips of the original have them (common/anime/FoxAnim/Hand).
#pragma once
#include <string>
#include <vector>

#include "scene/gestures.h"
#include "scene/player.h"

namespace pes::scene {

class Hands {
 public:
  // `names`: of the clips by number, as the game's program lists them. Throws when a file is missing or not as expected.
  Hands(Assets& assets, const Rig& rig, const std::vector<std::string>& names);

  // `bones`: as Rig::bend gives them.
  void bend(std::vector<Affine>& bones, const Layers& left, const Layers& right) const;

 private:
  const Rig& rig_;
  std::vector<anim::PartClip> clips_;
};

}  // namespace pes::scene
