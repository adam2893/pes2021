// Little-endian reading with a check of the range, for the readers in this folder.
#pragma once
#include <cstdint>
#include <span>

#include "formats/anim/clip.h"

namespace pes::anim {

inline uint32_t little(std::span<const uint8_t> data, size_t at, size_t bytes) {
  if (at > data.size() || bytes > data.size() - at) throw Error("animation data: value behind the end");
  uint32_t v = 0;
  for (size_t i = 0; i < bytes; ++i) v |= static_cast<uint32_t>(data[at + i]) << (8 * i);
  return v;
}
inline uint8_t u8(std::span<const uint8_t> data, size_t at) { return static_cast<uint8_t>(little(data, at, 1)); }
inline uint16_t u16(std::span<const uint8_t> data, size_t at) { return static_cast<uint16_t>(little(data, at, 2)); }
inline uint32_t u32(std::span<const uint8_t> data, size_t at) { return little(data, at, 4); }

// `bits` up to 24; bit 0 is the lowest of byte 0.
inline uint32_t bit_field(std::span<const uint8_t> data, size_t bit, int bits) {
  const size_t first = bit / 8, last = (bit + static_cast<size_t>(bits) - 1) / 8;
  return little(data, first, last - first + 1) >> (bit % 8) & ((1u << bits) - 1);
}

}  // namespace pes::anim
