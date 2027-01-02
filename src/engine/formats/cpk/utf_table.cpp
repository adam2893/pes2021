#include "formats/cpk/utf_table.h"

#include <cstring>

#include "formats/cpk/error.h"

namespace pes::cpk {
namespace {

uint64_t be(const uint8_t* p, int bytes) {
  uint64_t v = 0;
  for (int i = 0; i < bytes; ++i) v = v << 8 | p[i];
  return v;
}

// Bounds-checked cursor over the table bytes.
struct Cur {
  const uint8_t* p;
  size_t n;
  size_t pos;
  const uint8_t* take(size_t k) {
    if (k > n - pos) throw Error("utf: read past end of table");
    const uint8_t* r = p + pos;
    pos += k;
    return r;
  }
};

int value_size(int type) {
  switch (type) {
    case 0: case 1: return 1;
    case 2: case 3: return 2;
    case 4: case 5: case 8: case 10: return 4;
    case 6: case 7: case 9: case 11: return 8;
  }
  throw Error("utf: unknown column type " + std::to_string(type));
}

// Caps against small hostile tables whose cells all point at one big string/blob.
constexpr uint64_t kMaxCopiedBytes = 64ull << 20;
constexpr size_t kMaxRows = size_t(1) << 20;
constexpr size_t kMaxCells = size_t(1) << 22;

}  // namespace

int UtfTable::column(const std::string& n) const {
  for (size_t i = 0; i < columns.size(); ++i)
    if (columns[i] == n) return int(i);
  return -1;
}

UtfTable parse_utf_table(const uint8_t* p, size_t n) {
  if (n < 32) throw Error("utf: table shorter than header");
  if (std::memcmp(p, "@UTF", 4) != 0) throw Error("utf: bad magic");
  const uint64_t body = be(p + 4, 4);
  if (body + 8 > n) throw Error("utf: body length past end of table");
  n = size_t(body + 8);
  const uint64_t rows_off = be(p + 10, 2) + 8, str_off = be(p + 12, 4) + 8, data_off = be(p + 16, 4) + 8;
  const uint64_t name_off = be(p + 20, 4);
  const size_t ncols = size_t(be(p + 24, 2)), row_len = size_t(be(p + 26, 2)), nrows = size_t(be(p + 28, 4));
  if (rows_off > n || str_off > n || data_off > n) throw Error("utf: section offset past end of table");
  if (row_len != 0 && nrows > (n - rows_off) / row_len) throw Error("utf: rows exceed table");
  if (nrows > n || nrows > kMaxRows || nrows * (ncols ? ncols : 1) > kMaxCells) throw Error("utf: implausible row count");

  uint64_t copied = 0;  // string + blob bytes materialised so far
  auto charge = [&](uint64_t k) {
    copied += k;
    if (copied > kMaxCopiedBytes) throw Error("utf: string/blob data exceeds copy cap");
  };

  auto str_at = [&](uint64_t off) {
    if (off >= n - str_off) throw Error("utf: string offset out of range");
    const uint8_t* s = p + str_off + off;
    const size_t max = size_t(n - str_off - off);
    const void* z = std::memchr(s, 0, max);
    if (!z) throw Error("utf: unterminated string");
    const size_t len = size_t(static_cast<const uint8_t*>(z) - s);
    charge(len);
    return std::string(reinterpret_cast<const char*>(s), len);
  };
  auto read_value = [&](Cur& c, int type) {
    UtfValue v;
    const uint8_t* b = c.take(size_t(value_size(type)));
    switch (type) {
      case 0: case 2: case 4: case 6: v.kind = UtfValue::Kind::Int; v.i = be(b, value_size(type)); break;
      case 1: v.kind = UtfValue::Kind::Int; v.i = uint64_t(int64_t(int8_t(b[0]))); break;
      case 3: v.kind = UtfValue::Kind::Int; v.i = uint64_t(int64_t(int16_t(be(b, 2)))); break;
      case 5: v.kind = UtfValue::Kind::Int; v.i = uint64_t(int64_t(int32_t(be(b, 4)))); break;
      case 7: v.kind = UtfValue::Kind::Int; v.i = be(b, 8); break;
      case 8: { uint32_t u = uint32_t(be(b, 4)); float f; std::memcpy(&f, &u, 4); v.kind = UtfValue::Kind::Float; v.f = f; break; }
      case 9: { uint64_t u = be(b, 8); std::memcpy(&v.f, &u, 8); v.kind = UtfValue::Kind::Float; break; }
      case 10: v.kind = UtfValue::Kind::String; v.s = str_at(be(b, 4)); break;
      case 11: {
        const uint64_t off = be(b, 4), len = be(b + 4, 4);
        if (data_off > n || off > n - data_off || len > n - data_off - off) throw Error("utf: data blob out of range");
        charge(len);
        v.kind = UtfValue::Kind::Data;
        v.d.assign(p + data_off + off, p + data_off + off + len);
        break;
      }
    }
    return v;
  };

  UtfTable t;
  t.name = str_at(name_off);
  Cur hdr{p, n, 32};
  struct Col { int type, storage; UtfValue constant; };
  std::vector<Col> cols;
  for (size_t i = 0; i < ncols; ++i) {
    const uint8_t* b = hdr.take(5);
    Col c{b[0] & 0x0f, b[0] >> 4, {}};
    t.columns.push_back(str_at(be(b + 1, 4)));
    if (c.storage == 3) c.constant = read_value(hdr, c.type);
    else if (c.storage != 1 && c.storage != 5) throw Error("utf: unknown column storage " + std::to_string(c.storage));
    else value_size(c.type);  // validate type
    cols.push_back(std::move(c));
  }
  bool per_row = false;
  for (const Col& c : cols) per_row = per_row || c.storage == 5;
  if (per_row && row_len == 0) throw Error("utf: per-row columns with zero row length");
  t.rows.reserve(nrows);
  for (size_t r = 0; r < nrows; ++r) {
    Cur rc{p + rows_off + r * row_len, row_len, 0};
    std::vector<UtfValue> row;
    row.reserve(ncols);
    for (const Col& c : cols) {
      if (c.storage == 1) row.emplace_back();
      else if (c.storage == 3) { charge(c.constant.s.size() + c.constant.d.size()); row.push_back(c.constant); }
      else row.push_back(read_value(rc, c.type));
    }
    t.rows.push_back(std::move(row));
  }
  return t;
}

}  // namespace pes::cpk
