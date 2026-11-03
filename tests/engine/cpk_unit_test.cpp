// CPK reader unit tests: every vector is built here from docs/formats/cpk.md, no game data.
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <map>
#include <sstream>

#include "formats/cpk/cpk.h"
#include "formats/cpk/crilayla.h"
#include "formats/cpk/utf_table.h"
#include "sha256.h"

using namespace pes::cpk;
using Bytes = std::vector<uint8_t>;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)
static bool throws(const std::function<void()>& f) {
  try { f(); } catch (const Error&) { return true; }
  return false;
}

static void be(Bytes& b, uint64_t v, int n) { for (int i = n - 1; i >= 0; --i) b.push_back(uint8_t(v >> (i * 8))); }
static void le(Bytes& b, uint64_t v, int n) { for (int i = 0; i < n; ++i) b.push_back(uint8_t(v >> (i * 8))); }

// ---- tiny @UTF writer. Columns: (name, type nibble, storage nibble); values given per row.
struct Cell { uint64_t i = 0; std::string s; };
struct Col { std::string name; int type, storage; };

static Bytes build_utf(const std::string& tname, const std::vector<Col>& cols, const std::vector<std::vector<Cell>>& rows) {
  Bytes strs, colb, rowb;
  std::map<std::string, uint32_t> pool;
  auto str = [&](const std::string& s) {
    if (!pool.count(s)) { pool[s] = uint32_t(strs.size()); strs.insert(strs.end(), s.begin(), s.end()); strs.push_back(0); }
    return pool[s];
  };
  auto put = [&](Bytes& b, int type, const Cell& c) {
    switch (type) {
      case 0: be(b, c.i, 1); break;
      case 2: be(b, c.i, 2); break;
      case 4: be(b, c.i, 4); break;
      case 6: be(b, c.i, 8); break;
      case 10: be(b, str(c.s), 4); break;
    }
  };
  const uint32_t tn = str(tname);
  size_t rowlen = 0;
  const size_t sz[12] = {1, 1, 2, 2, 4, 4, 8, 8, 4, 8, 4, 8};
  for (size_t ci = 0; ci < cols.size(); ++ci) {
    colb.push_back(uint8_t(cols[ci].storage << 4 | cols[ci].type));
    be(colb, str(cols[ci].name), 4);
    if (cols[ci].storage == 3) put(colb, cols[ci].type, rows[0][ci]);  // constant: value taken from row 0
    if (cols[ci].storage == 5) rowlen += sz[cols[ci].type];
  }
  for (const auto& r : rows)
    for (size_t ci = 0; ci < cols.size(); ++ci)
      if (cols[ci].storage == 5) put(rowb, cols[ci].type, r[ci]);
  while ((strs.size() & 7) != 0) strs.push_back(0);
  Bytes t = {'@', 'U', 'T', 'F'};
  const uint32_t rows_off = uint32_t(32 + colb.size() - 8), str_off = uint32_t(rows_off + rowb.size()),
                 data_off = uint32_t(str_off + strs.size());
  be(t, data_off, 4);  // body length (no data section)
  be(t, rows_off, 4); be(t, str_off, 4); be(t, data_off, 4); be(t, tn, 4);
  be(t, cols.size(), 2); be(t, rowlen, 2); be(t, rows.size(), 4);
  t.insert(t.end(), colb.begin(), colb.end());
  t.insert(t.end(), rowb.begin(), rowb.end());
  t.insert(t.end(), strs.begin(), strs.end());
  return t;
}

static Bytes wrap(const char* tag, Bytes t, bool mask) {
  if (mask) { uint8_t m = 0x5f; for (auto& c : t) { c ^= m; m = uint8_t(m * 0x15); } }
  Bytes o(tag, tag + 4);
  le(o, 0, 4); le(o, t.size(), 8);
  o.insert(o.end(), t.begin(), t.end());
  return o;
}

// ---- CRILAYLA encoder (greedy, offsets 3..8194) written from the format note.
struct BitOut {
  Bytes bytes; int used = 8;
  void put(uint32_t v, int n) {
    for (int i = n - 1; i >= 0; --i) {
      if (used == 8) { bytes.push_back(0); used = 0; }
      bytes.back() |= uint8_t(((v >> i) & 1) << (7 - used));
      ++used;
    }
  }
};
static Bytes crilayla_encode(const Bytes& prefix, const Bytes& body) {
  BitOut bo;
  const size_t n = body.size();
  size_t done = 0;
  while (done < n) {
    const size_t p = n - 1 - done;
    size_t best = 0, bo_off = 0;
    for (size_t off = 3; off <= 8194 && off <= done; ++off) {
      size_t l = 0;
      while (l <= p && p - l + off < n && body[p - l] == body[p - l + off]) ++l;
      if (l > best) { best = l; bo_off = off; }
    }
    if (best >= 3) {
      bo.put(1, 1); bo.put(uint32_t(bo_off - 3), 13);
      size_t v = best - 3;
      for (int i = 0;; ++i) {
        const int w = i < 4 ? (i == 0 ? 2 : i == 1 ? 3 : i == 2 ? 5 : 8) : 8;
        const size_t full = (size_t(1) << w) - 1;
        if (v >= full) { bo.put(uint32_t(full), w); v -= full; } else { bo.put(uint32_t(v), w); break; }
      }
      done += best;
    } else { bo.put(0, 1); bo.put(body[p], 8); ++done; }
  }
  Bytes o = {'C', 'R', 'I', 'L', 'A', 'Y', 'L', 'A'};
  le(o, n, 4); le(o, bo.bytes.size(), 4);
  o.insert(o.end(), bo.bytes.rbegin(), bo.bytes.rend());
  o.insert(o.end(), prefix.begin(), prefix.end());
  return o;
}

static Bytes sample_body() {
  Bytes b;
  const char* txt = "the quick brown fox ";
  for (int i = 0; i < 40; ++i) for (const char* c = txt; *c; ++c) b.push_back(uint8_t(*c));
  for (int i = 0; i < 700; ++i) b.push_back(uint8_t("xyz"[i % 3]));  // long run: extended length chunks
  for (int i = 0; i < 50; ++i) b.push_back(uint8_t(i * 37 + 11));      // mostly literals
  return b;
}

// ---- whole-archive builder
struct File { std::string dir, name; Bytes stored; uint64_t extracted; };
static Bytes build_cpk(const std::vector<File>& files, bool mask, uint64_t toc_override = 0) {
  Bytes content;
  std::vector<std::vector<Cell>> rows;
  for (size_t i = 0; i < files.size(); ++i) {
    rows.push_back({{0, files[i].dir}, {0, files[i].name}, {files[i].stored.size()}, {files[i].extracted},
                    {content.size()}, {i}});
    content.insert(content.end(), files[i].stored.begin(), files[i].stored.end());
    while (content.size() % 16) content.push_back(0);
  }
  const Bytes toc = wrap("TOC ", build_utf("CpkTocInfo", {{"DirName", 10, 5}, {"FileName", 10, 5}, {"FileSize", 4, 5},
                         {"ExtractSize", 4, 5}, {"FileOffset", 6, 5}, {"ID", 4, 5}}, rows), mask);
  const uint64_t toc_off = 0x800 + content.size();
  const Bytes hdr = wrap("CPK ", build_utf("CpkHeader", {{"ContentOffset", 6, 3}, {"TocOffset", 6, 5}},
                         {{{0x800}, {toc_override ? toc_override : toc_off}}}), mask);
  Bytes f = hdr;
  f.resize(0x800);
  f.insert(f.end(), content.begin(), content.end());
  f.insert(f.end(), toc.begin(), toc.end());
  return f;
}

static Archive open_bytes(const Bytes& b) {
  return Archive::from_stream(std::make_unique<std::istringstream>(std::string(b.begin(), b.end()), std::ios::binary));
}

int main() {
  // a. @UTF: all storage kinds, string pool, rows.
  {
    Bytes t = build_utf("T", {{"A", 4, 5}, {"B", 10, 5}, {"C", 2, 3}, {"D", 0, 1}}, {{{7}, {0, "hi"}, {513}, {}}, {{9}, {0, "yo"}, {}, {}}});
    UtfTable u = parse_utf_table(t.data(), t.size());
    CHECK(u.name == "T" && u.rows.size() == 2 && u.columns.size() == 4);
    CHECK(u.rows[0][0].i == 7 && u.rows[1][0].i == 9);
    CHECK(u.rows[0][1].s == "hi" && u.rows[1][1].s == "yo");
    CHECK(u.rows[1][2].i == 513);  // constant repeated in every row
    CHECK(u.rows[0][3].kind == UtfValue::Kind::Null);
    for (size_t cut : {size_t(0), size_t(10), size_t(31), t.size() - 1, t.size() - 20}) CHECK(throws([&] { parse_utf_table(t.data(), cut); }));
    Bytes bad = t; bad[4] = 0x7f;  // body length past end
    CHECK(throws([&] { parse_utf_table(bad.data(), bad.size()); }));
    bad = t; bad[28] = 0x7f;  // row count huge
    CHECK(throws([&] { parse_utf_table(bad.data(), bad.size()); }));
    bad = t; bad[20] = 0x00; bad[21] = 0x00; bad[22] = 0x7f;  // table-name string offset out of range
    CHECK(throws([&] { parse_utf_table(bad.data(), bad.size()); }));
  }
  // b. CRILAYLA round trip + malformed.
  {
    Bytes body = sample_body(), prefix(0x100);
    for (size_t i = 0; i < prefix.size(); ++i) prefix[i] = uint8_t(i ^ 0xa5);
    Bytes enc = crilayla_encode(prefix, body);
    CHECK(enc.size() < body.size());  // actually compressed
    Bytes expect = prefix; expect.insert(expect.end(), body.begin(), body.end());
    CHECK(crilayla_decompress(enc.data(), enc.size(), expect.size()) == expect);
    CHECK(throws([&] { crilayla_decompress(enc.data(), 12, 1 << 20); }));
    CHECK(throws([&] { crilayla_decompress(enc.data(), enc.size() - 1, 1 << 20); }));  // prefix cut
    CHECK(throws([&] { crilayla_decompress(enc.data(), enc.size(), expect.size() - 1); }));  // declared size too small
    Bytes bad = enc; bad[0] = 'X';
    CHECK(throws([&] { crilayla_decompress(bad.data(), bad.size(), 1 << 20); }));
    bad = enc; bad[8] = 0xff; bad[9] = 0xff;  // body size inflated: stream runs dry or implausible
    CHECK(throws([&] { crilayla_decompress(bad.data(), bad.size(), 1 << 30); }));
    // first token is a reference with nothing produced yet
    Bytes ref = {'C','R','I','L','A','Y','L','A', 10, 0, 0, 0, 2, 0, 0, 0, 0xff, 0xff};
    ref.resize(ref.size() + 0x100);
    CHECK(throws([&] { crilayla_decompress(ref.data(), ref.size(), 1 << 20); }));
  }
  // c. archive: masked and plain, raw + compressed entries.
  {
    Bytes body = sample_body(), prefix(0x100, 0x42), raw = {1, 2, 3, 4, 5};
    Bytes expect = prefix; expect.insert(expect.end(), body.begin(), body.end());
    std::vector<File> files = {{"a\\b", "raw.bin", raw, raw.size()},
                               {"c", "packed.bin", crilayla_encode(prefix, body), expect.size()}};
    for (bool mask : {true, false}) {
      Archive a = open_bytes(build_cpk(files, mask));
      CHECK(a.entries().size() == 2);
      CHECK(a.entries()[0].path() == "a/b/raw.bin" && a.entries()[0].id == 0);
      CHECK(a.entries()[1].path() == "c/packed.bin" && a.entries()[1].extracted_size == expect.size());
      CHECK(a.extract(a.entries()[0]) == raw);
      CHECK(a.extract(a.entries()[1]) == expect);
    }
    // malformed archives
    const Bytes good = build_cpk(files, true);
    CHECK(throws([&] { open_bytes({}); }));
    CHECK(throws([&] { open_bytes(Bytes(good.begin(), good.begin() + 10)); }));
    CHECK(throws([&] { open_bytes(Bytes(good.begin(), good.begin() + 0x20)); }));          // header cut
    CHECK(throws([&] { open_bytes(Bytes(good.begin(), good.end() - 30)); }));              // TOC cut
    CHECK(throws([&] { open_bytes(build_cpk(files, true, good.size() + 100)); }));         // TocOffset past EOF
    CHECK(throws([&] { open_bytes(build_cpk(files, true, 0xffffffffffffff00ull)); }));     // TocOffset huge
    std::vector<File> far = files; far[0].stored = Bytes(raw.size());
    Bytes b = build_cpk(far, true);
    Archive okA = open_bytes(b);
    Entry e = okA.entries()[0];
    e.offset = b.size() - 2;  // entry runs past EOF
    CHECK(throws([&] { okA.extract(e); }));
    e = okA.entries()[0]; e.stored_size = ~0ull;
    CHECK(throws([&] { okA.extract(e); }));
    e = okA.entries()[0]; e.extracted_size = 99;  // differs but data is not CRILAYLA
    CHECK(throws([&] { okA.extract(e); }));
    // entry offset past EOF is rejected at open
    std::vector<File> over = files; over[0].stored = Bytes(1 << 20);  // sizes declared, bytes cut below
    Bytes ob = build_cpk(over, true);
    CHECK(throws([&] { open_bytes(Bytes(ob.begin(), ob.begin() + 0x800 + 100)); }));
  }
  // d. regression: hostile tables / archives (review findings 1, 2, 5).
  {
    // constant string cell shared by many rows: 40 rows x 4 MiB = 160 MiB of copies must be refused
    Bytes t = build_utf("T", {{"S", 10, 3}}, [] { std::vector<std::vector<Cell>> r(40, std::vector<Cell>{{0, ""}}); r[0][0].s = std::string(4 << 20, 'a'); return r; }());
    CHECK(throws([&] { parse_utf_table(t.data(), t.size()); }));
    // row count above the cap (table padded via a long name so the old size-based check passes)
    Bytes r = build_utf(std::string((1 << 20) + 100, 'n'), {{"C", 4, 3}}, {{{1}}});
    r[28] = 0; r[29] = 0x10; r[30] = 0; r[31] = 1;  // nrows = (1<<20)+1
    CHECK(throws([&] { parse_utf_table(r.data(), r.size()); }));
    // per-row column with row_len 0
    Bytes z = build_utf("T", {{"A", 4, 5}}, {{{1}}});
    z[26] = 0; z[27] = 0;
    CHECK(throws([&] { parse_utf_table(z.data(), z.size()); }));
    // CRILAYLA declared output above the fixed cap must be refused before allocating
    Bytes big = {'C','R','I','L','A','Y','L','A'};
    le(big, 300000000, 4); le(big, 1000000, 4);
    big.resize(0x10 + 1000000 + 0x100);
    bool capped = false;
    try { crilayla_decompress(big.data(), big.size(), uint64_t(1) << 40); }
    catch (const Error& e) { capped = std::string(e.what()).find("output cap") != std::string::npos; }
    CHECK(capped);
    // unsafe entry names are rejected at open
    const Bytes raw = {1, 2, 3};
    const std::pair<const char*, const char*> bad[] = {{"d", "../x"}, {"../..", "x"}, {"d\\..\\e", "x"}, {"/abs", "x"}, {"d", "a//b"}, {"d//e", "x"}, {"d", "/x"}};
    for (const auto& pr : bad)
      CHECK(throws([&] { open_bytes(build_cpk({{pr.first, pr.second, raw, raw.size()}}, true)); }));
    CHECK(!throws([&] { open_bytes(build_cpk({{"d\\e", "ok.bin", raw, raw.size()}}, true)); }));
  }
  std::printf(failures ? "cpk_unit_test: %d FAILED\n" : "cpk_unit_test: ok\n", failures);
  return failures ? 1 : 0;
}
