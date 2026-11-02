// CRI @UTF table reader. Format note: docs/formats/cpk.md
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace pes::cpk {

struct UtfValue {
  enum class Kind { Null, Int, Float, String, Data } kind = Kind::Null;
  uint64_t i = 0;  // integers (signed types are sign-extended into the 64 bits)
  double f = 0;
  std::string s;
  std::vector<uint8_t> d;
};

struct UtfTable {
  std::string name;
  std::vector<std::string> columns;
  std::vector<std::vector<UtfValue>> rows;  // rows[r][column index]; constants filled in
  int column(const std::string& n) const;   // -1 if absent
};

// `p` points at "@UTF" (already decrypted); throws Error on malformed input.
UtfTable parse_utf_table(const uint8_t* p, size_t n);

}  // namespace pes::cpk
