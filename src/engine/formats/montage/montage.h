// The parts that the original builds faces from (Asset/model/character/face/montage: lists of points, parts of a face, the skull). Little-endian. Layouts
// found in the files themselves and checked on all of them (docs/formats/montage.md, tests/engine/montage_unit_test.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pes::montage {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};
using Vec3 = std::array<float, 3>;
using Matrix = std::array<std::array<float, 4>, 3>;

// Skin_<colour>_<shape>.bin and FaceParts*.bin: a surface without its triangles.
struct Surface {
  std::vector<Vec3> places, normals, along, across;  // the last two: both directions of the picture; any of them may be missing (empty)
};
Surface read_surface(std::span<const uint8_t> file);

// parts.bin and facebonepoint.bin: which point of the model takes how much from which point of a part.
struct PartList {
  struct Row {
    uint32_t point = 0;  // of the face's model
    float share = 0;
    uint32_t corner = 0, from = 0;  // tells the rows of one point apart; point of the part's Surface
  };
  std::string name;
  std::vector<Row> rows;
};
std::vector<PartList> read_part_lists(std::span<const uint8_t> file);
const PartList* find(std::span<const PartList> lists, std::string_view name);  // null when there is none

// skull.bin: the bones that give a built face its proportions, and what hangs on them.
struct Skull {
  struct Bone {
    std::string name;
    Matrix to_bone{};  // from the model's space to the bone's at rest
  };
  struct Hold {
    std::array<float, 4> shares{};
    std::array<uint32_t, 4> bones{};
    uint32_t kind = 0;  // bit 1: an eyelash, which keeps its normal; bit 2: the shade of an eye, whose normal comes from the eye's middle; others unknown
    uint32_t same = 0;  // a point at the same place: both lie on a seam of the pictures, or itself
  };
  std::vector<Bone> bones;
  std::vector<Hold> points;  // as many as the face's model has
  std::vector<std::array<uint32_t, 3>> triangles;
};
Skull read_skull(std::span<const uint8_t> file);

// resetFaceData.bin, baseFaceData1.bin: where the bones stand for a face.
struct Stand {
  std::string name;
  Matrix to_model{};
  Vec3 place{}, size{1, 1, 1};
};
std::vector<Stand> read_stands(std::span<const uint8_t> file);

}  // namespace pes::montage
