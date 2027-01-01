// The pictures of players in the menus: DDS files of one picture, decoded to RGBA. The game's own are BC7 (block compression 7, 16 bytes for 4 x 4
// pixels; written from the public description of the format, Khronos Data Format Specification, BPTC). Pictures of mods are also BC3 ("DXT5"), BC1
// ("DXT1") or 32 bits a pixel. Other DDS files are refused; of several sizes in one file the largest is taken.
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
