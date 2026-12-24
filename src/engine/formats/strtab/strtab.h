// The game's text files (<language>/string/*.str): numbered UTF-8 texts in groups. A WESYS wrapper (formats/pesdb/pesdb.h unwrap) around: u32 number
// of groups, u32, then per group {u32 offset, u32 size, u32 name offset}; a group: u32 number of texts, u32 group number, then per text {u32 index,
// u16 bytes, u16 characters, u32 offset inside the group}. A text's number is group << 16 | index. Layout read from the installed file (session 131).
// "%s" / "%d" take the values in order; "%2$s|" takes the second (the bar ends the place holder).
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>

namespace pes::strtab {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

class TextTable {
 public:
  // Reads a file as it lies in the archive and adds its texts; a number already known is replaced (a later file overrides an earlier one). Throws Error,
  // or pesdb::Error for a bad wrapper; the table is unchanged then.
  void add(const uint8_t* data, size_t size);
  std::optional<std::string_view> find(uint32_t number) const;
  size_t size() const { return texts_.size(); }

 private:
  std::unordered_map<uint32_t, std::string> texts_;
};

}  // namespace pes::strtab
