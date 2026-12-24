// Collision mesh reader (PES 2021 common/render/model/bg/hit/**/*.geom: goals, boards, stands). Little-endian.
// Layout read from four files and checked against the faces the running game reported (docs/me/slice-a.md): +0 magic, +8 file
// size, +0xF0 the box around everything. Behind it one box node per mesh (0x50 bytes, first word 0x01020004, way to the next
// one at +4 in 16-byte units, 0 at the end) with its mesh node: low half of the first word 2, face count in the top byte,
// group bits at +0x1C (4 goal, 8 boards, 2 stand), way to the vertex table at +0x20 in 16-byte units, faces from +0x30 (four
// u16 and a flag word).
// Vertex table: +4 first vertex and +12 base vector (added to every vertex), both counted in 16 bytes from the data at +0x10.
// Stadium coordinates in metres.
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <vector>

namespace pes::geom {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

using Point = std::array<float, 3>;
using Face = std::array<Point, 4>;  // corners in order; the front is where they run anticlockwise

struct Mesh {
  uint32_t groups = 0;
  std::vector<Face> faces;
};

std::vector<Mesh> parse(std::span<const uint8_t> file);  // throws Error on a bad magic or anything out of range

}  // namespace pes::geom
