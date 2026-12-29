// PNG reader for the pictures the game and its mods keep as single files (club emblems, manager portraits).
// The game's files use palettes of 4 and 8 bits and RGBA; every form of 8 bits or fewer without interlacing is read.
#pragma once
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace pes::png {

struct Error : std::runtime_error { using std::runtime_error::runtime_error; };
struct Picture { int width = 0, height = 0; std::vector<uint8_t> rgba; };   // rows from the top, straight alpha

Picture parse(std::span<const uint8_t> file);   // throws Error

}  // namespace pes::png
