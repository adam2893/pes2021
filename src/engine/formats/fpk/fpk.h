// FPK packages (Fox Engine): the files of a model, a light set or a face under their original names. Little-endian.
// "foxfpk" and two bytes, u8 at +6 'd' for the kind with scene data (.fpkd), +36 u32 files, +40 u32 references; from +48 a row of 48 bytes per file: u64 way to
// the bytes, u64 size, u64 way to the name, u64 its length, 16 bytes of MD5; then 16 bytes per reference: u64 way to the name, u64 its length.
// Often kept in a WESYS wrapper (afp::unwrap). Checked on every package of the game (tests/engine/model_golden_test.cpp).
#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace pes::fpk {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct File {
  std::string path;     // as written in the package, e.g. /Assets/pes16/model/bg/st048/scenes/st048_pitch.fmdl
  size_t offset = 0, size = 0;
};

class Package {
 public:
  explicit Package(std::vector<uint8_t> bytes);  // plain or in its wrapper; throws Error
  const std::vector<File>& files() const { return files_; }
  const std::vector<std::string>& references() const { return references_; }
  std::span<const uint8_t> bytes(const File& file) const { return std::span(bytes_).subspan(file.offset, file.size); }
  const File* find(std::string_view name) const;  // by the last part of the path; null when there is none

 private:
  std::vector<uint8_t> bytes_;
  std::vector<File> files_;
  std::vector<std::string> references_;
};

// The bytes of a file without its WESYS wrapper, if it has one.
std::vector<uint8_t> plain(std::vector<uint8_t> bytes);

}  // namespace pes::fpk
