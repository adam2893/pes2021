// Unit tests: hand-built ftex buffers (format note: docs/formats/ftex.md) and malformed inputs.
#include <zlib.h>

#include <cstdio>
#include <cstring>
#include <functional>
#include <vector>

#include "formats/ftex/ftex.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static void p16(Buf& b, size_t o, unsigned v) { b[o] = v & 255; b[o + 1] = v >> 8 & 255; }
static void p32(Buf& b, size_t o, uint32_t v) { p16(b, o, v & 0xffff); p16(b, o + 2, v >> 16); }
static Buf zip(const Buf& d) {
  uLongf n = compressBound(uLong(d.size()));
  Buf o(n);
  compress(o.data(), &n, d.data(), uLong(d.size()));
  o.resize(n);
  return o;
}
static Buf header(unsigned fmt, unsigned w, unsigned h, unsigned mips, unsigned type = 1) {
  Buf b(64, 0);
  std::memcpy(b.data(), "FTEX", 4);
  float v = 2.04f;
  std::memcpy(&b[4], &v, 4);
  p16(b, 8, fmt); p16(b, 10, w); p16(b, 12, h); p16(b, 14, 1); b[16] = uint8_t(mips); p32(b, 28, type);
  return b;
}
static void mip(Buf& b, uint32_t off, uint32_t us, uint32_t cs, unsigned idx, unsigned chunks) {
  size_t o = b.size(); b.resize(o + 16, 0);
  p32(b, o, off); p32(b, o + 4, us); p32(b, o + 8, cs); b[o + 12] = uint8_t(idx); p16(b, o + 14, chunks);
}
static Buf pattern(size_t n, uint8_t seed) { Buf d(n); for (size_t i = 0; i < n; ++i) d[i] = uint8_t(seed + i * 7); return d; }
static bool throws(const Buf& b) {
  try { pes::ftex::parse(b.data(), b.size()); } catch (const pes::ftex::Error&) { return true; }
  return false;
}

int main() {
  using namespace pes::ftex;
  // BC1 8x8, 2 mips: raw level 0 (32 bytes), zlib level 1 (8 bytes)
  {
    Buf l0 = pattern(32, 1), l1 = pattern(8, 9), z1 = zip(l1);
    Buf b = header(2, 8, 8, 2);
    const uint32_t base = 64 + 32;
    mip(b, base, 32, 0, 0, 0);
    mip(b, base + 32, 8, uint32_t(z1.size()), 1, 0);
    b.insert(b.end(), l0.begin(), l0.end());
    b.insert(b.end(), z1.begin(), z1.end());
    Texture t = parse(b.data(), b.size());
    CHECK(t.format == PixelFormat::BC1 && t.width == 8 && t.height == 8 && t.mip_count == 2 && t.mips.size() == 2);
    CHECK(t.mips[0] == l0 && t.mips[1] == l1);
    Buf dds = to_dds(t);
    CHECK(dds.size() == 128 + 40 && std::memcmp(dds.data(), "DDS ", 4) == 0 && std::memcmp(&dds[84], "DXT1", 4) == 0);
    CHECK(dds[12] == 8 && dds[16] == 8 && dds[28] == 2 && dds[20] == 32);
    CHECK(Buf(dds.begin() + 128, dds.end()) == [&] { Buf x = l0; x.insert(x.end(), l1.begin(), l1.end()); return x; }());
  }
  // BC7 8x4 (32 bytes), chunked: one zlib chunk and one stored chunk of 16 bytes each. The mark of a stored one is the top bit of its offset: a zlib chunk can
  // be as long as what it holds (2,356 levels of the game's textures are)
  for (const size_t mixed : {3, 6}) {
    Buf a(16, 7), c = pattern(16, 50);
    for (size_t i = 0; i < mixed; ++i) a[i] = uint8_t(40 + 11 * i);
    const Buf za = zip(a);
    CHECK((za.size() == 16) == (mixed == 6));
    Buf b = header(11, 8, 4, 1);
    mip(b, 64 + 16, 32, 0, 0, 2);
    Buf img(16, 0);
    const uint32_t zo = 16, so = 16 + uint32_t(za.size());
    p16(img, 0, uint32_t(za.size())); p16(img, 2, 16); p32(img, 4, zo);
    p16(img, 8, 16); p16(img, 10, 16); p32(img, 12, so | 0x80000000u);
    img.insert(img.end(), za.begin(), za.end());
    img.insert(img.end(), c.begin(), c.end());
    b.insert(b.end(), img.begin(), img.end());
    Texture t = parse(b.data(), b.size());
    Buf want = a; want.insert(want.end(), c.begin(), c.end());
    CHECK(t.format == PixelFormat::BC7 && t.mips[0] == want);
    Buf dds = to_dds(t);
    CHECK(dds.size() == 128 + 20 + 32 && dds[84] == 'D' && dds[85] == 'X' && dds[86] == '1' && dds[87] == '0' && dds[128] == 98);
  }
  // Short data is zero padded; long data truncated
  {
    Buf b = header(0, 2, 2, 1);
    mip(b, 80, 8, 0, 0, 0);
    Buf d = pattern(8, 1);
    b.insert(b.end(), d.begin(), d.end());
    Texture t = parse(b.data(), b.size());
    CHECK(t.mips[0].size() == 16 && Buf(t.mips[0].begin(), t.mips[0].begin() + 8) == d && t.mips[0][15] == 0);
    Buf dds = to_dds(t);
    CHECK(dds[88] == 32 && dds.size() == 128 + 16);  // 32 bpp, no DX10 header
  }
  // Cube map: 6 faces * 1 mip of BC1 4x4
  {
    Buf b = header(2, 4, 4, 1, 5);
    for (int f = 0; f < 6; ++f) mip(b, 64 + 96 + f * 8, 8, 0, 0, 0);
    for (int f = 0; f < 6; ++f) { Buf d = pattern(8, uint8_t(f)); b.insert(b.end(), d.begin(), d.end()); }
    Texture t = parse(b.data(), b.size());
    CHECK(t.cube && t.mips.size() == 6 && t.mips[5] == pattern(8, 5));
    CHECK(to_dds(t)[113] == 0xfe);  // caps2 high byte
  }
  // Malformed inputs must throw Error, not crash
  {
    Buf good = header(2, 4, 4, 1);
    mip(good, 80, 8, 0, 0, 0);
    Buf d = pattern(8, 1); good.insert(good.end(), d.begin(), d.end());
    CHECK(!throws(good));
    CHECK(throws(Buf{}));
    CHECK(throws(Buf(good.begin(), good.begin() + 63)));
    CHECK(throws(Buf(good.begin(), good.begin() + 70)));   // truncated mip table
    CHECK(throws(Buf(good.begin(), good.end() - 1)));      // image data past end
    Buf x;
    x = good; x[0] = 'X'; CHECK(throws(x));
    x = good; float v = 3.0f; std::memcpy(&x[4], &v, 4); CHECK(throws(x));
    x = good; p16(x, 8, 5); CHECK(throws(x));               // unknown format id
    x = good; x[16] = 0; CHECK(throws(x));
    x = good; x[32] = 1; CHECK(throws(x));                  // ftexs side file
    x = good; x[64 + 12] = 1; CHECK(throws(x));             // wrong mip index
    x = good; p32(x, 64, 0xfffffff0u); CHECK(throws(x));    // offset past end
    x = good; p32(x, 64 + 4, 0xffffffffu); CHECK(throws(x));
    x = good; x[16] = 255; CHECK(throws(x));                // mip table far past end
    x = good; p16(x, 10, 65535); p16(x, 12, 65535); p16(x, 14, 65535); CHECK(throws(x));  // size cap or short table
    x = good; p16(x, 64 + 14, 3); CHECK(throws(x));         // chunk table past end
    x = good; p32(x, 64 + 8, 8); CHECK(throws(x));          // bad zlib data (raw pattern)
    // huge texture with valid-looking tables: must hit the size cap, not allocate
    x = header(13, 65535, 65535, 1); mip(x, 80, 1, 0, 0, 0); CHECK(throws(x));
  }
  // regression: chunk must inflate to its declared size; ftexs-number byte must be 0
  {
    Buf z = zip(pattern(4, 1));
    Buf b = header(2, 4, 4, 1);
    mip(b, 80, 8, 0, 0, 1);
    Buf img(8, 0);
    p16(img, 0, uint32_t(z.size())); p16(img, 2, 8); p32(img, 4, 8);  // declares 8 bytes, inflates to 4
    img.insert(img.end(), z.begin(), z.end());
    b.insert(b.end(), img.begin(), img.end());
    CHECK(throws(b));
    Buf good = header(2, 4, 4, 1);
    mip(good, 80, 8, 0, 0, 0);
    Buf d = pattern(8, 1); good.insert(good.end(), d.begin(), d.end());
    CHECK(!throws(good));
    good[64 + 13] = 1;
    CHECK(throws(good));
  }
  std::printf(failures ? "ftex_unit_test: %d failure(s)\n" : "ftex_unit_test: ok\n", failures);
  return failures ? 1 : 0;
}
