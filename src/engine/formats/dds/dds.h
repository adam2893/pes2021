// The pictures of players in the menus: DDS files of one BC7 picture (block compression 7, 16 bytes for 4 x 4 pixels), decoded to RGBA.
// Written from the public description of the format (Khronos Data Format Specification, BPTC). Other DDS files are refused.
#pragma once
#include <cstdint>
#include <span>
#include <vector>

namespace pes::dds {

struct Picture { int width = 0, height = 0; std::vector<uint8_t> rgba; };
Picture parse(std::span<const uint8_t> file);   // throws std::runtime_error

// One block to 16 pixels, row by row. A block of the reserved mode is transparent black.
void decode_bc7(const uint8_t block[16], uint8_t rgba[64]);

}  // namespace pes::dds
