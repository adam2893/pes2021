#include "formats/cpk/cpk.h"

#include <fstream>
#include <sstream>

#include "formats/cpk/crilayla.h"
#include "formats/cpk/utf_table.h"

namespace pes::cpk {
namespace {

constexpr uint64_t kDefaultContentOffset = 0x800;

std::vector<uint8_t> read_at(std::istream& in, uint64_t base, uint64_t size, uint64_t off, uint64_t len) {
  if (off > size || len > size - off) throw Error("cpk: range past end of file");
  std::vector<uint8_t> b;
  if (len == 0) return b;
  b.resize(size_t(len));
  in.clear();
  in.seekg(std::streamoff(base + off));
  in.read(reinterpret_cast<char*>(b.data()), std::streamsize(len));
  if (!in || uint64_t(in.gcount()) != len) throw Error("cpk: short read");
  return b;
}

// Outer wrapper: 4-char tag, u32, u64 LE length, then the (usually XOR-masked) @UTF table.
UtfTable read_table(std::istream& in, uint64_t base, uint64_t size, uint64_t off, const char* tag) {
  const auto h = read_at(in, base, size, off, 16);
  if (std::string(h.begin(), h.begin() + 4) != tag) throw Error(std::string("cpk: expected table ") + tag);
  uint64_t len = 0;
  for (int i = 7; i >= 0; --i) len = len << 8 | h[8 + i];
  if (len > (uint64_t(1) << 28)) throw Error("cpk: table larger than 256 MiB");
  auto body = read_at(in, base, size, off + 16, len);  // bounds-checked against the file first
  if (body.size() < 4 || std::string(body.begin(), body.begin() + 4) != "@UTF") {
    uint8_t m = 0x5f;
    for (auto& c : body) { c ^= m; m = uint8_t(m * 0x15); }
  }
  return parse_utf_table(body.data(), body.size());
}

uint64_t cell_u(const UtfTable& t, size_t row, int col) {
  const UtfValue& v = t.rows[row][size_t(col)];
  if (v.kind != UtfValue::Kind::Int) throw Error("cpk: non-integer cell in column " + t.columns[size_t(col)]);
  return v.i;
}
std::string cell_s(const UtfTable& t, size_t row, int col) {
  const UtfValue& v = t.rows[row][size_t(col)];
  if (v.kind != UtfValue::Kind::String) throw Error("cpk: non-string cell in column " + t.columns[size_t(col)]);
  return v.s;
}

// Entry names must stay inside the archive root: no "..", no empty segments, no leading separator.
// A single trailing separator on a directory is tolerated (path() strips it); an empty dir is allowed.
void check_name(std::string s, bool is_dir) {
  for (auto& ch : s) if (ch == '\\') ch = '/';
  if (is_dir && !s.empty() && s.back() == '/') s.pop_back();
  if (s.empty()) return;
  size_t start = 0;
  for (;;) {
    const size_t end = s.find('/', start);
    const std::string seg = s.substr(start, end == std::string::npos ? end : end - start);
    if (seg.empty() || seg == "..") throw Error("cpk: unsafe entry name '" + s + "'");
    if (end == std::string::npos) return;
    start = end + 1;
  }
}

}  // namespace

std::string Entry::path() const {
  std::string d = dir, n = name;
  for (auto& c : d) if (c == '\\') c = '/';
  for (auto& c : n) if (c == '\\') c = '/';
  while (!d.empty() && d.back() == '/') d.pop_back();
  size_t k = 0;
  while (k < n.size() && n[k] == '/') ++k;
  return d + "/" + n.substr(k);
}

Archive Archive::open(const std::string& path, uint64_t base, uint64_t size) {
  Archive a;
  a.in_ = std::make_unique<std::ifstream>(path, std::ios::binary);
  if (!*a.in_) throw Error("cpk: cannot open " + path);
  a.path_ = path;
  a.base_ = base;
  a.size_ = size;
  a.read_contents();
  return a;
}

Archive Archive::open(const std::string& path) {
  std::ifstream f(path, std::ios::binary | std::ios::ate);
  if (!f) throw Error("cpk: cannot open " + path);
  const auto end = f.tellg();
  if (end < 0) throw Error("cpk: cannot size " + path);
  return open(path, 0, uint64_t(end));
}

Archive Archive::from_stream(std::unique_ptr<std::istream> in) {
  Archive a;
  a.in_ = std::move(in);
  a.in_->seekg(0, std::ios::end);
  const auto end = a.in_->tellg();
  if (end < 0) throw Error("cpk: cannot size stream");
  a.size_ = uint64_t(end);
  a.read_contents();
  return a;
}

Archive Archive::inside(const Entry& e) const {
  if (!path_.empty() && e.stored_size == e.extracted_size) return open(path_, base_ + e.offset, e.stored_size);
  const auto bytes = extract(e);
  return from_stream(std::make_unique<std::istringstream>(std::string(bytes.begin(), bytes.end()), std::ios::binary));
}

void Archive::read_contents() {
  const UtfTable hdr = read_table(*in_, base_, size_, 0, "CPK ");
  if (hdr.rows.empty()) throw Error("cpk: empty header table");
  const int toc_c = hdr.column("TocOffset"), content_c = hdr.column("ContentOffset");
  if (toc_c < 0 || hdr.rows[0][size_t(toc_c)].kind != UtfValue::Kind::Int)
    throw Error("cpk: no TocOffset (ITOC-only archives are not supported)");
  uint64_t content = kDefaultContentOffset;
  if (content_c >= 0 && hdr.rows[0][size_t(content_c)].kind == UtfValue::Kind::Int)
    content = hdr.rows[0][size_t(content_c)].i;

  // File offsets are relative to the TOC start when the TOC sits before ContentOffset
  // (PES: TocOffset 0x800, ContentOffset 0x1000, file offsets counted from 0x800).
  const uint64_t toc_off = cell_u(hdr, 0, toc_c);
  if (toc_off > 0 && toc_off < content) content = toc_off;
  const UtfTable toc = read_table(*in_, base_, size_, toc_off, "TOC ");
  const int cd = toc.column("DirName"), cn = toc.column("FileName"), cs = toc.column("FileSize"),
            co = toc.column("FileOffset"), ce = toc.column("ExtractSize"), ci = toc.column("ID");
  if (cd < 0 || cn < 0 || cs < 0 || co < 0 || ce < 0) throw Error("cpk: TOC lacks required columns");

  entries_.reserve(toc.rows.size());
  for (size_t r = 0; r < toc.rows.size(); ++r) {
    Entry e;
    e.dir = cell_s(toc, r, cd);
    e.name = cell_s(toc, r, cn);
    check_name(e.dir, true);
    check_name(e.name, false);
    e.stored_size = cell_u(toc, r, cs);
    e.extracted_size = cell_u(toc, r, ce);
    const uint64_t rel = cell_u(toc, r, co);
    if (rel > UINT64_MAX - content) throw Error("cpk: entry offset overflow");
    e.offset = rel + content;
    if (e.offset > size_ || e.stored_size > size_ - e.offset)
      throw Error("cpk: entry '" + e.path() + "' lies past end of file");
    if (ci >= 0 && toc.rows[r][size_t(ci)].kind == UtfValue::Kind::Int) e.id = int64_t(toc.rows[r][size_t(ci)].i);
    entries_.push_back(std::move(e));
  }
}

std::vector<uint8_t> Archive::extract(const Entry& e) const {
  if (e.offset > size_ || e.stored_size > size_ - e.offset) throw Error("cpk: entry past end of file");
  auto stored = read_at(*in_, base_, size_, e.offset, e.stored_size);
  if (e.stored_size == e.extracted_size) return stored;
  if (stored.size() < 8 || std::string(stored.begin(), stored.begin() + 8) != "CRILAYLA")
    throw Error("cpk: sizes differ but entry is not CRILAYLA: " + e.path());
  auto out = crilayla_decompress(stored.data(), stored.size(), e.extracted_size);
  if (out.size() != e.extracted_size) throw Error("cpk: decompressed size mismatch: " + e.path());
  return out;
}

}  // namespace pes::cpk
