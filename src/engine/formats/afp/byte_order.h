// Movies with the smallest byte first. The game's own all have the largest first (magic C1 D0 B2 0B); a layout of the community (handball modification
// v0.21) has 0B B2 D0 C1 and every number the other way round, field by field: read by comparing it with the original of the same page, in which all tags but
// a few changed ones are equal after this exchange (1 January 2027, probable).
#pragma once
#include <cstdint>
#include <span>

namespace pes::afp {

inline constexpr uint32_t kSmallFirst = 0x0BB2D0C1;   // the magic of such a movie, read with the largest byte first
// Turns header, classes, labels, frames and tags to the usual order. The scripts from header word 0x3c on stay as they are: script.cpp reads both.
// Throws Error when a part does not lie inside the movie.
void exchange_movie(std::span<uint8_t> movie);

}  // namespace pes::afp
