// Body clips of PES 2021 (common/anime/FoxAnim/Body/body_anime_file*.mtar): archives of Fox Engine animations ("gani"). Little-endian.
// An archive: +4 u32 count, from +0x20 one entry of 16 bytes per clip (u32 key of the name, u32 number, u32 way to the data, u32 size).
// A clip: at +0x90 u32 groups, u32 channels, u32, u32 frames, u32, then one u32 way per group, counted from +0x90. A group: u32, u8 channels, three bytes,
// then 8 bytes per channel: u32 way to its keys counted from here, i16 channel, u8, i8 bits per value (12 and 20 rotation, 16 position).
// Position keys: three half floats, then i8 frames to the next key. Rotation keys: a share of the angle and of two axis parts, three signs, eight bits of
// frames to the next key, without gaps. The last key has no step. Layout after pes-gani (MIT, Copyright (c) 2026 pes-gani contributors), checked on all
// 4,389 clips (docs/me/animation.md).
// The skeleton is its own file (CharacterAssets/body_anim_skel.ask): i32 version, i32 bones, then 44 bytes per bone: i32 way to its name, i32 bone it hangs
// on (-1: none), its place there (four floats), its rotation at rest (four floats). Layout from the same source. The clips hang on body_anim_skel.ask, which has no
// rotations; those of the bones' own axes are in body_render_skel.ask, for the same bones.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string_view>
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
inline constexpr size_t kBones = 20, kPelvis = 1, kBelly = 8, kChest = 9, kNeck = 10, kHead = 11, kLeftCollar = 12, kLeftHand = 15, kRightCollar = 16, kRightHand = 19;
struct Bone {
  int on = -1;  // the bone it hangs on, always an earlier one
  Point at;     // its place there, metres
};
using Skeleton = std::array<Bone, kBones>;

// How the bones are turned, each against the one it hangs on.
struct Pose {
  Point hips;  // how far they are from their place at rest, metres
  std::array<Rotation, kBones> turns;
};
Pose other_side(const Pose& pose);                      // left and right change places
Pose mixed(const Pose& a, const Pose& b, float share);  // bone by bone, each on an arc, as the game mixes clips

// Parts of the body a clip is laid over: how much of it shows on each of the 15 parts of the rig (body_skel.frig). 0 to 2: root and hips, 3 to 6: legs and feet,
// then belly, chest, neck, head, left arm and hand, right arm and hand.
struct Mask {
  std::array<float, 15> parts{};
};
Pose laid_over(const Pose& under, const Pose& over, const Mask& mask, float share);

// Places seen from the root, metres for a body of normal size; x to the side, y up, z ahead.
struct Stance {
  Point left_foot, right_foot, head;
  Point pelvis, belly, chest, left_knee, right_knee, left_hand, right_hand;
  Point left_heel, left_toes, right_heel, right_toes;  // the ends of the line that the foot is drawn round when it meets another leg
};
Stance stance_of(const Pose& pose, const Skeleton& skeleton);

struct Joint {
  Point at;
  Rotation turned;
};
std::array<Joint, kBones> joints_of(const Pose& pose, const Skeleton& skeleton);  // the bones as the file has their axes, seen from the root
Joint belly_of(const Pose& pose, const Skeleton& skeleton);  // seen from the root; its x goes along the bone to the chest, y to his back
float trunk_way(const Pose& pose);  // where the belly points around the vertical, degrees, -180 to 180
// By how many degrees the belly would have to turn on the hips to face a place, -180 to 180.
float waist_turn_to(const Pose& pose, const Skeleton& skeleton, const Point& place);

// One clip as far as the movement on the pitch needs it: the way and the turn of the root and the bones of a Skeleton.
struct Clip {
  uint32_t key = 0;  // strcode32 of the name
  int frames = 0;
  Track<Point> way;       // metres; x to the side, z ahead
  Track<Rotation> turn;
  Track<Point> hips = Track<Point>(1);  // how far they are from their place at rest
  std::array<Track<Rotation>, kBones> bones = resting();  // each against the one it hangs on

  // `frame` may lie between two keys (a straight line, for the turn the shorter way); outside it is held at the ends.
  Point way_at(float frame) const;
  float turn_at(float frame) const;  // around the vertical, degrees, -180 to 180
  Pose pose_at(float frame) const;

 private:
  static std::array<Track<Rotation>, kBones> resting() {
    std::array<Track<Rotation>, kBones> bones;
    bones.fill(Track<Rotation>(1));
    return bones;
  }
};

// Clips in the order of their data. Throws Error on anything out of range.
std::vector<Clip> read_clips(std::span<const uint8_t> archive);
// A mask of the rig by its name. The rig: +12 u32 parts, +28 u32 way to the masks; there u32 parts, u32 masks, then a u32 way to each, counted from there. A mask:
// u32 key of the name, 12 characters of the name, a float for each part.
std::vector<float> read_mask_parts(std::span<const uint8_t> rig, std::string_view name);
Mask read_mask(std::span<const uint8_t> rig, std::string_view name);  // of the body
Skeleton read_skeleton(std::span<const uint8_t> file);
using RestTurns = std::array<Rotation, kBones>;  // from each bone's own axes (x along it) to those of the body at rest
RestTurns read_rest_turns(std::span<const uint8_t> file);

// For clips with other bones than the body's (part_clip.h): one channel of a clip, and its value at a frame. Empty when the clip has no such channel.
int frames_of(std::span<const uint8_t> clip);
Track<Rotation> turns_of(std::span<const uint8_t> clip, int channel);
Track<Point> places_of(std::span<const uint8_t> clip, int channel);
Rotation value_at(const Track<Rotation>& track, float frame);
Point value_at(const Track<Point>& track, float frame);

}  // namespace pes::anim
