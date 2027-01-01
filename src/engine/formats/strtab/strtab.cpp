#include "formats/strtab/strtab.h"

#include <iterator>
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

// The code 0x11, "r" and a letter from "a" stands for the name of a game of the series (table at 0x1401D70D7).
void name_games(std::string& text) {
  static constexpr std::string_view kNames[] = {"PES 2021", "PES 2021", "PES", "PES", "PES 2021", "PES 2021", "PES 2020", "PES 2020",
                                                "PES 2021 LITE", "PES 2021 LITE", "PES 2021 DEMO", "PES 2021 DEMO", "myPES", "eFootball PES 2021 SEASON UPDATE"};
  for (size_t at = 0; (at = text.find("\x11r", at)) != std::string::npos;) {
    const size_t which = at + 2 < text.size() ? size_t(uint8_t(text[at + 2])) - 'a' : std::size(kNames);
    if (which >= std::size(kNames)) { at += 2; continue; }
    text.replace(at, 3, kNames[which]);
    at += kNames[which].size();
  }
}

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
      name_games(text);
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
