// Skeletons of the original models (.skl), e.g. body.skl of the character package: where each bone is in the pose the models were built in. Little-endian.
// u32 way to the rows, u32 bones, u32 size of a row (56), u32 way to the names; a row: i32 way to the name, i32 parent (-1: none), then three rows of four
// floats: how the bone is turned and, in the last column, where it is, both in the space of the model. Helper bones (dsk_*) mostly have no parent: the program
// moves them. Checked on all skeletons of the players and their cloth (tests/engine/model_golden_test.cpp).
#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pes::skl {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct Bone {
  std::string name;
  int parent = -1;
  std::array<std::array<float, 4>, 3> rest{};  // bone to model
};
struct Skeleton {
  std::vector<Bone> bones;
  int find(std::string_view name) const;  // -1 when there is none
};

Skeleton parse(std::span<const uint8_t> file);  // throws Error

}  // namespace pes::skl
