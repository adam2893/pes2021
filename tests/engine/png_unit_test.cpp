// Unit tests of the PNG reader: pictures built here with every row filter, palettes, small depths, and broken files.
#include <zlib.h>

#include <cstdio>
#include <cstring>

#include "formats/png/png.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static void be32(Buf& b, uint32_t v) { for (int i = 24; i >= 0; i -= 8) b.push_back(uint8_t(v >> i)); }
static void chunk(Buf& b, const char* name, const Buf& data) {
  be32(b, uint32_t(data.size()));
  b.insert(b.end(), name, name + 4);
  b.insert(b.end(), data.begin(), data.end());
  be32(b, 0);   // the reader does not check sums
}
static Buf file(int w, int h, int depth, int type, const Buf& rows, const Buf& palette = {}, const Buf& alpha = {}, int lace = 0) {
  Buf b = {0x89, 'P', 'N', 'G', 13, 10, 26, 10}, head, packed(compressBound(uLong(rows.size())));
  be32(head, uint32_t(w)); be32(head, uint32_t(h));
  for (const int v : {depth, type, 0, 0, lace}) head.push_back(uint8_t(v));
  uLongf n = uLongf(packed.size());
  compress(packed.data(), &n, rows.data(), uLong(rows.size()));
  packed.resize(n);
  chunk(b, "IHDR", head);
  if (!palette.empty()) chunk(b, "PLTE", palette);
  if (!alpha.empty()) chunk(b, "tRNS", alpha);
  chunk(b, "IDAT", Buf(packed.begin(), packed.begin() + long(n / 2)));   // in two pieces, as writers may
  chunk(b, "IDAT", Buf(packed.begin() + long(n / 2), packed.end()));
  chunk(b, "IEND", {});
  return b;
}
static bool throws(const Buf& b) {
  try { pes::png::parse(b); } catch (const pes::png::Error&) { return true; }
  return false;
}

int main() {
  // RGBA, 3 x 5, one row per filter, filtered here from the picture.
  constexpr int w = 3, h = 5;
  Buf picture(size_t(w * h * 4));
  for (size_t i = 0; i < picture.size(); ++i) picture[i] = uint8_t(i * 37 + i * i);
  Buf rows;
  const auto at = [&](int x, int y) { return x < 0 || y < 0 ? 0 : int(picture[size_t(y * w * 4 + x)]); };
  for (int y = 0; y < h; ++y) {
    rows.push_back(uint8_t(y));
    for (int x = 0; x < w * 4; ++x) {
      const int a = at(x - 4, y), b = at(x, y - 1), c = x < 4 ? 0 : at(x - 4, y - 1), p = a + b - c;
      const int near = std::abs(p - a) <= std::abs(p - b) && std::abs(p - a) <= std::abs(p - c) ? a : std::abs(p - b) <= std::abs(p - c) ? b : c;
      const int by[] = {0, a, b, (a + b) / 2, near};
      rows.push_back(uint8_t(at(x, y) - by[y]));
    }
  }
  const auto rgba = pes::png::parse(file(w, h, 8, 6, rows));
  CHECK(rgba.width == w && rgba.height == h && rgba.rgba == picture);

  const Buf palette = {1, 2, 3, 4, 5, 6, 7, 8, 9}, alpha = {0, 128};   // the third colour has no entry: opaque
  const auto four = pes::png::parse(file(3, 1, 4, 3, {0, 0x21, 0x00}, palette, alpha));
  CHECK((four.rgba == Buf{7, 8, 9, 255, 4, 5, 6, 128, 1, 2, 3, 0}));
  const auto eight = pes::png::parse(file(2, 1, 8, 3, {0, 1, 2}, palette, alpha));
  CHECK((eight.rgba == Buf{4, 5, 6, 128, 7, 8, 9, 255}));
  CHECK((pes::png::parse(file(9, 1, 1, 0, {0, 0x80, 0x80})).rgba[32] == 255));
  CHECK((pes::png::parse(file(1, 1, 8, 2, {0, 9, 8, 7})).rgba == Buf{9, 8, 7, 255}));
  CHECK((pes::png::parse(file(1, 1, 8, 4, {0, 9, 8})).rgba == Buf{9, 9, 9, 8}));

  const Buf good = file(w, h, 8, 6, rows);
  CHECK(throws({}));
  CHECK(throws(Buf(good.begin(), good.end() - 20)));
  CHECK(throws(file(w, h, 8, 6, rows, {}, {}, 1)));                      // interlaced
  CHECK(throws(file(w, h, 16, 6, rows)));
  CHECK(throws(file(w, h + 1, 8, 6, rows)));                             // fewer rows than announced
  CHECK(throws(file(1, 1, 8, 0, {5, 0})));                               // no such filter
  CHECK(throws(file(0, 1, 8, 0, {0})));
  CHECK(throws(file(100000, 1, 8, 0, {0})));
  std::printf("%s\n", failures ? "FAILED" : "png unit ok");
  return failures != 0;
}
