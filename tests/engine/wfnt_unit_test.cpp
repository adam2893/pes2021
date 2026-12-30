// Synthetic WFNT font (no game data): header, sorted glyph table, 4-bit unpacking with odd width, UTF-8 lookup, errors.
#include <cstdio>
#include <vector>

#include "formats/wfnt/wfnt.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
static void put32(Buf& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i))); }

static Buf make(uint8_t bpp) {
  Buf b(0x18, 0);
  b[0] = 'W'; b[1] = 'F'; b[2] = 'N'; b[3] = 'T'; b[8] = bpp;
  b[0xc] = 2; b[0x14] = 0x18;
  // glyph 'A' (w=3,h=2, stride 2), glyph U+00E9 (UTF-8 c3 a9; w=2,h=1); data at 0x40 and 0x50.
  put32(b, 'A'); for (uint8_t v : {4, 4, 3, 2, 1, 4, 5, 0}) b.push_back(v); put32(b, 0x40);
  put32(b, 0xC3A9); for (uint8_t v : {2, 2, 2, 1, 0xFF, 0xFC, 3, 0}) b.push_back(v); put32(b, 0x50);
  b.resize(0x60, 0);
  const uint8_t a[] = {0x1F, 0x20, 0x00, 0xA0};  // row0: 1 15 2 (pad 0); row1: 0 0 10
  for (int i = 0; i < 4; ++i) b[0x40 + i] = a[i];
  b[0x50] = 0x8F;
  return b;
}

int main() {
  namespace w = pes::wfnt;
  CHECK(w::pack_utf8(0xE9) == 0xC3A9 && w::pack_utf8('A') == 'A' && w::pack_utf8(0x4E00) == 0xE4B880 && w::pack_utf8(0x110000) == 0);
  w::Font f(make(4));
  CHECK(f.glyphs().size() == 2 && f.bpp() == 4);
  const w::Glyph* g = f.find('A');
  CHECK(g && g->w == 3 && g->h == 2 && g->bearing_x == 1 && g->bearing_y == 4 && g->advance == 5);
  CHECK((f.alpha(*g) == Buf{17, 255, 34, 0, 0, 170}));
  const w::Glyph* e = f.find(0xE9);
  CHECK(e && e->bearing_x == -1 && e->bearing_y == -4);   // left of the pen, below the baseline
  CHECK(e && (f.alpha(*e) == Buf{136, 255}));
  CHECK(!f.find('B') && !f.find(0x110000));
  auto thrown = [](auto fn) { try { fn(); } catch (const w::Error&) { return true; } return false; };
  CHECK(thrown([] { Buf b = make(4); b[0] = 'X'; w::Font f(b); }));
  CHECK(thrown([] { Buf b = make(4); b[0x18 + 12] = 0x5F; w::Font f(b); }));  // data offset past end
  CHECK(thrown([] { Buf b = make(4); b[0x18 + 16] = 'A'; b[0x19 + 16] = 0; b[0x1a + 16] = 0; b[0x1b + 16] = 0; w::Font f(b); }));  // not ascending
  CHECK(thrown([] { Buf b = make(4); b[0xc] = 9; w::Font f(b); }));  // table longer than the blob
  CHECK(thrown([] { w::Font f(make(32)); f.alpha(f.glyphs()[0]); }));
  CHECK(w::parse_file(make(4).data(), make(4).size()).size() == 1);
  std::printf(failures ? "wfnt unit: FAILED\n" : "wfnt unit: ok\n");
  return failures ? 1 : 0;
}
