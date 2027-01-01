#include "formats/fpk/fpk.h"

#include <algorithm>
#include <cstring>

#include "formats/afp/afp.h"

namespace pes::fpk {
namespace {

constexpr size_t kHeader = 48, kRow = 48, kReference = 16;

template <typename T>
T at(const std::vector<uint8_t>& b, size_t o) {
  T v;
  std::memcpy(&v, &b[o], sizeof v);
  return v;
}

// A range of the package; its two words are at `o`.
std::pair<size_t, size_t> range(const std::vector<uint8_t>& b, size_t o) {
  const uint64_t way = at<uint64_t>(b, o), size = at<uint64_t>(b, o + 8);
  if (way > b.size() || size > b.size() - way) throw Error("fpk: range behind the end");
  return {size_t(way), size_t(size)};
}
std::string text(const std::vector<uint8_t>& b, size_t o) {
  const auto [way, size] = range(b, o);
  return {reinterpret_cast<const char*>(b.data()) + way, size};
}

}  // namespace

std::vector<uint8_t> plain(std::vector<uint8_t> bytes) {
  return bytes.size() >= 16 && std::memcmp(&bytes[3], "WESYS", 5) == 0 ? afp::unwrap(bytes.data(), bytes.size()) : bytes;
}

Package::Package(std::vector<uint8_t> bytes) : bytes_(plain(std::move(bytes))) {
  const auto& b = bytes_;
  if (b.size() < kHeader || std::memcmp(b.data(), "foxfpk", 6) != 0) throw Error("fpk: no package");
  const uint64_t files = at<uint32_t>(b, 36), references = at<uint32_t>(b, 40);
  if (files * kRow + references * kReference > b.size() - kHeader) throw Error("fpk: tables behind the end");
  for (size_t i = 0; i < files; ++i) {
    const size_t row = kHeader + i * kRow;
    const uint64_t offset = at<uint64_t>(b, row), size = at<uint64_t>(b, row + 8);
    if (offset > b.size()) throw Error("fpk: range behind the end");
    files_.push_back({text(b, row + 16), size_t(offset), size_t(std::min<uint64_t>(size, b.size() - offset))});  // three packages of the game claim nine bytes more than they have
  }
  for (size_t i = 0; i < references; ++i) references_.push_back(text(b, kHeader + files * kRow + i * kReference));
}

const File* Package::find(std::string_view name) const {
  for (const File& f : files_)
    if (std::string_view(f.path).substr(f.path.rfind('/') + 1) == name) return &f;
  return nullptr;
}

}  // namespace pes::fpk
