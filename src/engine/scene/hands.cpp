#include "scene/hands.h"

#include <algorithm>

namespace pes::scene {

Hands::Hands(Assets& assets, const Rig& rig, const std::vector<std::string>& names) : rig_(rig) {
  const std::string folder = "common/anime/FoxAnim/Hand/";
  const auto read = [&](const std::string& path) { return fpk::plain(assets.files().read(folder + path)); };
  const anim::PartRig channels = anim::read_part_rig(read("CharacterAssets/pes_human_hand_141203.frig"), rig.hand().bones.size());
  for (const std::string& name : names) clips_.push_back(anim::read_part_clip(read("Animations/" + name + ".gani"), channels));
}

void Hands::bend(std::vector<Affine>& bones, const Layers& left, const Layers& right) const {
  const auto& skeleton = rig_.hand().bones;
  for (const bool is_right : {false, true}) {
    const Layers& layers = is_right ? right : left;
    const auto turn_of = [&](size_t bone, const Showing& one) {
      const auto& track = clips_.at(size_t(one.clip)).bones[bone].turn;
      return track.empty() ? anim::Rotation{} : anim::value_at(track, one.seconds * anim::kFramesPerSecond);
    };
    // The first layer is the ground and shows whole, unless it has no share and another one has: then they lie over the hand at rest.
    const bool grounded = layers.on[0].share > 0 || std::ranges::none_of(layers.on, [](const Showing& s) { return s.share > 0.05f; });
    const size_t hand = size_t(rig_.bone_of_joint(is_right ? anim::kRightHand : anim::kLeftHand)), first = rig_.first_of_hand(is_right);
    const Affine &rest = rig_.skeleton().bones[hand].rest, on_pitch = after(bones[hand], rest), back = inverse(rest);
    struct Place { anim::Joint now; Point at_rest; };
    std::vector<Place> places(skeleton.size());  // in the axes of the left hand
    for (size_t b = 0; b < skeleton.size(); ++b) {
      if (skeleton[b].on < 0) continue;  // the hand itself
      anim::Rotation turn = grounded ? turn_of(b, layers.on[0]) : anim::Rotation{};
      for (size_t i = 1; i < layers.on.size(); ++i)
        if (layers.on[i].share > 0) turn = between(turn, turn_of(b, layers.on[i]), layers.on[i].share);
      const Place& on = places[size_t(skeleton[b].on)];
      Place& own = places[b];
      own = {{anim::sum(on.now.at, anim::turned(on.now.turned, skeleton[b].at)), anim::after(on.now.turned, turn)}, anim::sum(on.at_rest, skeleton[b].at)};
      // From the finger at rest to where it is now. The right hand is the left one in a mirror across its z.
      anim::Rotation r = own.now.turned;
      const Point moved = anim::turned(r, own.at_rest);
      Point by{own.now.at.x - moved.x, own.now.at.y - moved.y, own.now.at.z - moved.z};
      if (is_right) r.x = -r.x, r.y = -r.y, by.z = -by.z;
      bones[first + b] = after(after(on_pitch, affine(r, by)), back);
    }
  }
}

}  // namespace pes::scene
