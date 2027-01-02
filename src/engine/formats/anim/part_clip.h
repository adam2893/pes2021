// Clips of fingers and faces (common/anime/FoxAnim/{Hand,Face}): each clip is a file of its own with the layout of a clip in the archive of body clips (clip.h);
// which channels belong to which bone stands in the rig. Little-endian.
// Skeleton (.ask of hand and face): i32 version 2, i32 bones, from 0x14 on 28 bytes a bone: i32 way to its name from here, i32 bone it hangs on (-1: none), its
// place there (four floats); then, at the next multiple of 16, its turn at rest (four floats each).
// Rig (.frig): +12 u32 units, +16 u32 channels, from +32 a u32 way to each unit. A unit: u32 kind (1: the root's way over the ground, 4: a turn, 5 and 7: a turn and
// a place), then i16 each: channels, 1, bone before, three more, bone (+16), its channels (+18, +20).
#pragma once
#include <string>

#include "formats/anim/clip.h"

namespace pes::anim {

struct PartSkeleton {
  struct Bone {
    std::string name;
    int on = -1;    // always an earlier one
    Point at;       // there, metres
    Rotation turn;  // of the one file where it is a turn at rest (*_render_skel), else none
  };
  std::vector<Bone> bones;
};
PartSkeleton read_part_skeleton(std::span<const uint8_t> file);

struct PartRig {
  struct Channels { int turn = -1, place = -1, part = -1; };  // part: its number in the masks (read_mask_parts)
  std::vector<Channels> bones;  // in the order of the skeleton
};
PartRig read_part_rig(std::span<const uint8_t> file, size_t bones);

struct PartClip {
  struct Tracks {
    Track<Rotation> turn;  // empty: it stays at rest
    Track<Point> place;    // how far it is from its place at rest
  };
  int frames = 0;
  std::vector<Tracks> bones;
};
PartClip read_part_clip(std::span<const uint8_t> file, const PartRig& rig);

}  // namespace pes::anim
