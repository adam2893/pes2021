#include "formats/skl/skl.h"

#include <algorithm>
#include <cstring>

namespace pes::skl {
namespace {

constexpr size_t kRow = 56;

template <typename T>
T at(std::span<const uint8_t> b, size_t o) {
  T v;
  std::memcpy(&v, &b[o], sizeof v);
  return v;
}

}  // namespace

int Skeleton::find(std::string_view name) const {
  const auto it = std::find_if(bones.begin(), bones.end(), [&](const Bone& b) { return b.name == name; });
  return it == bones.end() ? -1 : int(it - bones.begin());
}

Skeleton parse(std::span<const uint8_t> b) {
  if (b.size() < 12) throw Error("skl: no skeleton");  // one without bones ends there
  const size_t rows = at<uint32_t>(b, 0), count = at<uint32_t>(b, 4);
  if (at<uint32_t>(b, 8) != kRow) throw Error("skl: unknown row size");
  if (rows > b.size() || count > (b.size() - rows) / kRow) throw Error("skl: bones behind the end");
  Skeleton s;
  for (size_t i = 0; i < count; ++i) {
    const size_t row = rows + i * kRow, name = at<uint32_t>(b, row);
    const auto end = name < b.size() ? std::find(b.begin() + std::ptrdiff_t(name), b.end(), uint8_t(0)) : b.end();
    if (end == b.end()) throw Error("skl: name behind the end");
    Bone bone{{b.begin() + std::ptrdiff_t(name), end}, at<int32_t>(b, row + 4), {}};
    if (bone.parent < -1 || bone.parent >= int(count)) throw Error("skl: bone on one that is not there");
    std::memcpy(bone.rest.data(), &b[row + 8], sizeof bone.rest);
    s.bones.push_back(std::move(bone));
  }
  return s;
}

}  // namespace pes::skl
