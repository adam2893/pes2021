// Reads the sections of the game's constant files (common/match/constant/, dt18_all.cpk).
#pragma once

#include <array>
#include <bit>
#include <cstdint>
#include <span>
#include <stdexcept>

namespace pes::match {

// A section is a run of 4-byte fields in declaration order. A scalar is stored in place; an array is stored as the offset, from the start of
// the section, of its values.
class SectionReader {
 public:
  explicit SectionReader(std::span<const uint8_t> section) : bytes_(section) {}

  void read(float& out) { out = std::bit_cast<float>(next()); }
  void read(int32_t& out) { out = static_cast<int32_t>(next()); }
  template <typename T, size_t N>
  void read(std::array<T, N>& out) {
    SectionReader values(bytes_);
    values.at_ = next();
    if (values.at_ == 0) throw std::runtime_error("tuning section: missing array");
    for (T& v : out) values.read(v);
  }
  // A structure inside the section, stored like an array: a reader for it.
  SectionReader part() {
    SectionReader inner(bytes_);
    inner.at_ = next();
    if (inner.at_ == 0) throw std::runtime_error("tuning section: missing structure");
    return inner;
  }
  void skip(size_t fields) { at_ += 4 * fields; }
  // Up to four flags share one 4-byte field.
  template <typename... Flags>
  void read_flags(Flags&... flags) {
    static_assert(sizeof...(Flags) <= 4);
    uint32_t word = next();
    ((flags = (word & 0xFF) != 0, word >>= 8), ...);
  }

 private:
  uint32_t next() {
    if (bytes_.size() < 4 || at_ > bytes_.size() - 4) throw std::runtime_error("tuning section: read outside the section");
    const uint8_t* p = bytes_.data() + at_;
    at_ += 4;
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
  }

  std::span<const uint8_t> bytes_;
  size_t at_ = 0;
};

}  // namespace pes::match
