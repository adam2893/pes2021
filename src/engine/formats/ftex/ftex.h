// ftex (Fox Engine texture) reader and DDS writer. Format note: docs/formats/ftex.md
#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace pes::ftex {

// Every malformed-input failure in this library is thrown as this type.
struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

enum class PixelFormat { BGRA8, R8, BC1, BC2, BC3, BC4, BC5, BC6H, BC7, RGBA16F, RGBA32F, RGB10A2, RG11B10F };

struct Texture {
  PixelFormat format = PixelFormat::BC1;
  uint32_t raw_format = 0;     // the ftex format id as stored
  float version = 0;
  uint32_t width = 0, height = 0, depth = 1, mip_count = 0;
  uint32_t texture_type = 0;   // raw flag word; bit 2 = cube map
  bool cube = false;
  uint32_t layers = 1;         // of an array (bit 4 of the flag word), such as the fabrics of clothes
  // Face-major: faces * mip_count entries (1 face, 6 for a cube map, or one for each layer). Each is exactly the
  // size the format needs for that level (short data is zero padded, long data truncated).
  std::vector<std::vector<uint8_t>> mips;
};

// Throws Error. Supports self-contained ftex files only (no .ftexs side files).
Texture parse(const uint8_t* data, size_t size);
// Byte size of one mip level of a texture of this format.
uint64_t mip_size(PixelFormat f, uint32_t width, uint32_t height, uint32_t depth, uint32_t level);
// DDS file bytes: same layout as the pes-file-tools oracle produces.
std::vector<uint8_t> to_dds(const Texture& t);

}  // namespace pes::ftex
