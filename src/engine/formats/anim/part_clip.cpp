#include "formats/anim/part_clip.h"

#include <bit>

#include "formats/anim/bytes.h"

namespace pes::anim {
namespace {
constexpr uint32_t kMost = 256;  // bones or units; the game's have 31 and 32
float number(std::span<const uint8_t> file, size_t at) { return std::bit_cast<float>(u32(file, at)); }
}  // namespace

PartSkeleton read_part_skeleton(std::span<const uint8_t> file) {
  constexpr size_t kFirst = 0x14, kRow = 28;
  const uint32_t count = u32(file, 4);
  if (u32(file, 0) != 2 || count == 0 || count > kMost) throw Error("skeleton of a part: another version, or no bones");
  const size_t turns = (0x10 + kRow * count + 15) / 16 * 16;
  PartSkeleton out;
  for (size_t i = 0; i < count; ++i) {
    const size_t at = kFirst + kRow * i, q = turns + 16 * i;
    PartSkeleton::Bone bone{{}, static_cast<int32_t>(u32(file, at + 4)), {number(file, at + 8), number(file, at + 12), number(file, at + 16)},
                            {number(file, q), number(file, q + 4), number(file, q + 8), number(file, q + 12)}};
    if (bone.on >= static_cast<int>(i)) throw Error("skeleton of a part: a bone before the one it hangs on");
    for (size_t c = at + u32(file, at); u8(file, c) != 0; ++c) bone.name += static_cast<char>(u8(file, c));
    out.bones.push_back(std::move(bone));
  }
  return out;
}

PartRig read_part_rig(std::span<const uint8_t> file, size_t bones) {
  const uint32_t units = u32(file, 12);
  if (units > kMost) throw Error("rig of a part: too many units");
  PartRig rig;
  rig.bones.resize(bones);
  for (uint32_t i = 0; i < units; ++i) {
    const size_t unit = u32(file, 32 + 4 * i);
    const uint32_t kind = u32(file, unit);
    if (kind == 1) continue;
    const size_t bone = u16(file, unit + 16);
    if ((kind != 4 && kind != 5 && kind != 7) || bone >= bones) throw Error("rig of a part: a unit of another kind");
    rig.bones[bone] = {u16(file, unit + 18), kind == 4 ? -1 : int(u16(file, unit + 20)), int(i)};
  }
  return rig;
}

PartClip read_part_clip(std::span<const uint8_t> file, const PartRig& rig) {
  PartClip clip{frames_of(file), {}};
  for (const PartRig::Channels& c : rig.bones)
    clip.bones.push_back({c.turn < 0 ? Track<Rotation>{} : turns_of(file, c.turn), c.place < 0 ? Track<Point>{} : places_of(file, c.place)});
  return clip;
}

}  // namespace pes::anim
