#include "formats/strtab/strtab.h"

#include <utility>
#include <vector>

#include "formats/pesdb/pesdb.h"

namespace pes::strtab {
namespace {

struct Bytes {
  const std::vector<uint8_t>& data;
  size_t first = 0, size = 0;
  void need(size_t at, size_t n) const { if (at > size || n > size - at) throw Error("text file: a record lies outside the file"); }
  uint32_t u16(size_t at) const { need(at, 2); return data[first + at] | data[first + at + 1] << 8; }
  uint32_t u32(size_t at) const { return u16(at) | u16(at + 2) << 16; }
  Bytes part(size_t at, size_t n) const { need(at, n); return {data, first + at, n}; }
};

}  // namespace

void TextTable::add(const uint8_t* data, size_t size) {
  const std::vector<uint8_t> raw = pesdb::unwrap(data, size);
  const Bytes file{raw, 0, raw.size()};
  std::vector<std::pair<uint32_t, std::string>> read;
  const uint32_t groups = file.u32(0);
  for (size_t g = 0; g < groups; ++g) {
    const Bytes group = file.part(file.u32(8 + 12 * g), file.u32(12 + 12 * g));
    const uint32_t count = group.u32(0), number = group.u32(4);
    for (size_t k = 0; k < count; ++k) {
      const size_t at = 8 + 12 * k;
      const uint32_t index = group.u32(at), bytes = group.u16(at + 4), offset = group.u32(at + 8);
      group.need(offset, bytes);
      std::string text(raw.begin() + ptrdiff_t(group.first + offset), raw.begin() + ptrdiff_t(group.first + offset + bytes));
      while (!text.empty() && text.back() == '\0') text.pop_back();
      read.emplace_back(number << 16 | index, std::move(text));
    }
  }
  for (auto& [n, text] : read) texts_.insert_or_assign(n, std::move(text));
}

std::optional<std::string_view> TextTable::find(uint32_t number) const {
  const auto it = texts_.find(number);
  return it == texts_.end() ? std::nullopt : std::optional<std::string_view>(it->second);
}

}  // namespace pes::strtab
