// Body clips of PES 2021 (common/anime/FoxAnim/Body/body_anime_file*.mtar): archives of Fox Engine animations ("gani"). Little-endian.
// An archive: +4 u32 count, from +0x20 one entry of 16 bytes per clip (u32 key of the name, u32 number, u32 way to the data, u32 size).
// A clip: at +0x90 u32 groups, u32 channels, u32, u32 frames, u32, then one u32 way per group, counted from +0x90. A group: u32, u8 channels, three bytes,
// then 8 bytes per channel: u32 way to its keys counted from here, i16 channel, u8, i8 bits per value (12 and 20 rotation, 16 position).
// Position keys: three half floats, then i8 frames to the next key. Rotation keys: a share of the angle and of two axis parts, three signs, eight bits of
// frames to the next key, without gaps. The last key has no step. Layout after pes-gani (MIT, Copyright (c) 2026 pes-gani contributors), checked on all
// 4,389 clips (docs/me/animation.md).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace pes::anim {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct Point {
  float x = 0, y = 0, z = 0;
  bool operator==(const Point&) const = default;
};
struct Rotation {  // quaternion
  float x = 0, y = 0, z = 0, w = 1;
};
template <typename T>
struct Key {
  int frame = 0;  // 30 per second
  T value;
};
template <typename T>
using Track = std::vector<Key<T>>;  // never empty; the first key is at frame 0

inline constexpr int kFramesPerSecond = 30;

// One clip as far as the movement on the pitch needs it: the way and the turn of the root. The channels of the joints stay in the file.
struct Clip {
  uint32_t key = 0;  // strcode32 of the name
  int frames = 0;
  Track<Point> way;       // metres; x to the side, z ahead
  Track<Rotation> turn;

  // `frame` may lie between two keys (a straight line, for the turn the shorter way); outside it is held at the ends.
  Point way_at(float frame) const;
  float turn_at(float frame) const;  // around the vertical, degrees, -180 to 180
};

// Clips in the order of their data. Throws Error on anything out of range.
std::vector<Clip> read_clips(std::span<const uint8_t> archive);

}  // namespace pes::anim
