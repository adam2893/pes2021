// Unit tests with hand-built bytes (no game data): LZSS ring decoder, BC1/BC3 decoders, wrapper, container.
#include <zlib.h>

#include <cstdio>
#include <cstring>
#include <vector>

#include "formats/afp/afp.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static void put32(Buf& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i))); }

int main() {
  namespace afp = pes::afp;
  // LZSS: literals A B C D, then a match to ring position 0xFEE (where A was written), length 4.
  {
    const uint8_t s[] = {0x0f, 'A', 'B', 'C', 'D', 0xEE, 0xF1};
    Buf o = afp::lzss_decode(s, sizeof s);
    CHECK((o == Buf{'A', 'B', 'C', 'D', 'A', 'B', 'C', 'D'}));
    // Match from the zero-filled ring, length 3.
    const uint8_t z[] = {0x00, 0x00, 0x00};
    CHECK((afp::lzss_decode(z, sizeof z) == Buf{0, 0, 0}));
    // Truncated match is dropped, not read out of range.
    const uint8_t t[] = {0x01, 'X', 0x00};
    CHECK((afp::lzss_decode(t, sizeof t) == Buf{'X'}));
  }
  // Blocks are stored with the bytes of every 16-bit word exchanged (equal to the textures the original gives its
  // graphics card, capture of 28 December 2026).
  // BC1 4x4: endpoints red / blue; rows 0, 2 and 3 have the pixels 0,1,2,3, row 1 (stored first) only 0.
  {
    const uint8_t b[8] = {0xF8, 0x00, 0x00, 0x1F, 0x00, 0xE4, 0xE4, 0xE4};
    Buf o = afp::bc1_to_rgba(b, 8, 4, 4);
    CHECK(o.size() == 64);
    const uint8_t want[4][4] = {{255, 0, 0, 255}, {0, 0, 255, 255}, {170, 0, 85, 255}, {85, 0, 170, 255}};
    for (int x = 0; x < 4; ++x) CHECK(std::memcmp(&o[4 * x], want[x], 4) == 0);
    for (int x = 0; x < 4; ++x) CHECK(std::memcmp(&o[4 * (4 + x)], want[0], 4) == 0);
    CHECK(std::memcmp(&o[4 * 4 * 3 + 4 * 2], want[2], 4) == 0);  // the last row is like the first
    bool threw = false;
    try { afp::bc1_to_rgba(b, 7, 4, 4); } catch (const afp::Error&) { threw = true; }
    CHECK(threw);
    // 3-colour mode (c0 <= c1): index 2 is the midpoint, index 3 nothing at all (the credits over the background, capture of 1 January 2027).
    const uint8_t m[8] = {0x00, 0x1F, 0xF8, 0x00, 0xE4, 0xE4, 0xE4, 0xE4};
    Buf p = afp::bc1_to_rgba(m, 8, 4, 4);
    const uint8_t mid[4] = {127, 0, 127, 255}, blk[4] = {0, 0, 0, 0};
    CHECK(std::memcmp(&p[8], mid, 4) == 0);
    CHECK(std::memcmp(&p[12], blk, 4) == 0);
  }
  // BC3 4x4: alpha a0=255 a1=0, pixel 1 has index 1 (= a1), the others 0; colour red.
  {
    uint8_t b[16] = {0, 255, 0x00, 0x08, 0x00, 0x00, 0x00, 0x00};
    b[8] = 0xF8; b[9] = 0x00; b[10] = 0xF8; b[11] = 0x00; b[12] = b[13] = b[14] = b[15] = 0;
    Buf o = afp::bc3_to_rgba(b, 16, 4, 4);
    CHECK(o[3] == 255 && o[7] == 0 && o[11] == 255 && o[0] == 255 && o[1] == 0);
  }
  // Wrapper + container + package-magic rejection.
  {
    Buf inner;
    inner.assign(0x30, 0);
    inner[0] = 1; inner[4] = 8; inner[8] = 0x20; inner[12] = 4; inner[16] = 0x14;
    std::memcpy(&inner[0x14], "afp_x.apk", 10);
    std::memcpy(&inner[0x20], "TXP2", 4);
    uLongf n = compressBound(uLong(inner.size()));
    Buf z(n);
    compress(z.data(), &n, inner.data(), uLong(inner.size()));
    z.resize(n);
    Buf w = {0xff, 0x10, 'Q', 'W', 'E', 'S', 'Y', 'S'};
    put32(w, uint32_t(n)); put32(w, uint32_t(inner.size()));
    w.insert(w.end(), z.begin(), z.end());
    Buf u = afp::unwrap(w.data(), w.size());
    CHECK(u == inner);
    auto c = afp::parse_container(u);
    CHECK(c.size() == 1 && c[0].name == "afp_x.apk" && c[0].offset == 0x20 && c[0].size == 4);
    w[8] += 100;  // length beyond file
    bool threw = false;
    try { afp::unwrap(w.data(), w.size()); } catch (const afp::Error&) { threw = true; }
    CHECK(threw);
    threw = false;
    try { afp::Package p(Buf(0x80, 0)); } catch (const afp::Error&) { threw = true; }
    CHECK(threw);
  }
  std::printf("afp unit: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
}
