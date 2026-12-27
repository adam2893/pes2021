// Body clips of PES 2021 (common/anime/FoxAnim/Body/body_anime_file*.mtar): archives of Fox Engine animations ("gani"). Little-endian.
// An archive: +4 u32 count, from +0x20 one entry of 16 bytes per clip (u32 key of the name, u32 number, u32 way to the data, u32 size).
// A clip: at +0x90 u32 groups, u32 channels, u32, u32 frames, u32, then one u32 way per group, counted from +0x90. A group: u32, u8 channels, three bytes,
// then 8 bytes per channel: u32 way to its keys counted from here, i16 channel, u8, i8 bits per value (12 and 20 rotation, 16 position).
// Position keys: three half floats, then i8 frames to the next key. Rotation keys: a share of the angle and of two axis parts, three signs, eight bits of
// frames to the next key, without gaps. The last key has no step. Layout after pes-gani (MIT, Copyright (c) 2026 pes-gani contributors), checked on all
// 4,389 clips (docs/me/animation.md).
// The skeleton is its own file (CharacterAssets/body_anim_skel.ask): i32 version, i32 bones, then 44 bytes per bone: i32 way to its name, i32 bone it hangs
// on (-1: none), its place there (four floats), its rotation at rest (four floats, none in the game's file). Layout from the same source.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

#include "formats/anim/rotation.h"

namespace pes::anim {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

template <typename T>
struct Key {
  int frame = 0;  // 30 per second
  T value;
};
template <typename T>
using Track = std::vector<Key<T>>;  // never empty; the first key is at frame 0

inline constexpr int kFramesPerSecond = 30;

// The bones in the order of the file: hips, pelvis, three of the left and three of the right leg, belly, chest, neck, head, four of the left and four of the
// right arm (collar, upper arm, forearm, hand).
inline constexpr size_t kBones = 20;
struct Bone {
  int on = -1;  // the bone it hangs on, always an earlier one
  Point at;     // its place there, metres
};
using Skeleton = std::array<Bone, kBones>;

// The bones that decide where the trunk points. The rotations are each against the bone before, with w >= 0, so that clips can be mixed part by part.
struct Spine {
  Point hips_at;
  Rotation hips, belly;
};

// Places seen from the root, metres for a body of normal size; x to the side, y up, z ahead.
struct Stance {
  Point left_foot, right_foot, head;
  Point pelvis, belly, chest, left_knee, right_knee, left_hand, right_hand;
  Spine spine;
};

struct Joint {
  Point at;
  Rotation turned;
};
Joint belly_of(const Spine& spine, const Skeleton& skeleton);  // seen from the root; its x goes along the bone to the chest, y to his back
float trunk_way(const Spine& spine);  // where the belly points around the vertical, degrees, -180 to 180
// By how many degrees the belly would have to turn on the hips to face a place, -180 to 180.
float waist_turn_to(const Spine& spine, const Skeleton& skeleton, const Point& place);

// One clip as far as the movement on the pitch needs it: the way and the turn of the root and the bones of a Skeleton.
struct Clip {
  uint32_t key = 0;  // strcode32 of the name
  int frames = 0;
  Track<Point> way;       // metres; x to the side, z ahead
  Track<Rotation> turn;
  Track<Point> hips = Track<Point>(1);  // how far they are from their place at rest
  std::array<Track<Rotation>, kBones> bones = resting();  // each against the one it hangs on; of feet, hands and head only the places count, so they rest


  // `frame` may lie between two keys (a straight line, for the turn the shorter way); outside it is held at the ends.
  Point way_at(float frame) const;
  float turn_at(float frame) const;  // around the vertical, degrees, -180 to 180
  Stance stance_at(float frame, const Skeleton& skeleton) const;

 private:
  static std::array<Track<Rotation>, kBones> resting() {
    std::array<Track<Rotation>, kBones> bones;
    bones.fill(Track<Rotation>(1));
    return bones;
  }
};

// Clips in the order of their data. Throws Error on anything out of range.
std::vector<Clip> read_clips(std::span<const uint8_t> archive);
Skeleton read_skeleton(std::span<const uint8_t> file);

}  // namespace pes::anim
