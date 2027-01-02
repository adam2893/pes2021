// All animation data of the match, read from the game's files at run time. A file in a later archive (a mod) replaces the game's.
#pragma once
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "formats/anim/motion_info.h"
#include "formats/anim/selection.h"

namespace pes::vfs {
class Vfs;
}

namespace pes::anim {

struct AnimationData {
  std::vector<Clip> clips;  // by clip number
  Skeleton skeleton;
  RestTurns rest_turns;
  MotionInfo info;
  ClipChoices choices;
  DribbleClips dribbles;
  std::vector<std::vector<BlendPart>> blends;
  KickRows kick_rows;
  PersonalClips personal;
  PersonalTricks personal_tricks;
  struct Masks { Mask upper_body, left_arm, right_arm, arms; } masks;  // for a clip laid over the upper body
};

// `names`: the name of each clip number, as the game's executable lists them (platform::read_clip_names). The archives know a clip by its name only, so an
// archive that was written anew by a tool still gives the right clips. Throws Error or cpk::Error when a file is missing or damaged, or a name has no clip.
AnimationData load_animation_data(const vfs::Vfs& files, const std::vector<std::string>& names);

}  // namespace pes::anim
