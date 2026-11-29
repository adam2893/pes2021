// Synthetic tests (no game data): AFP 0x7f command parsing (field order, Q10/Q15, shared word, bit 3), display list
// place/modify/lifetime, the label-stop segment rule, and the WFNT text blitter (bearing, advance, UTF-8, missing glyphs, clipping).
#include <cstdio>
#include <vector>

#include "formats/afp/movie.h"
#include "formats/wfnt/wfnt.h"
#include "ui/compositor.h"
#include "ui/text.h"

using Buf = std::vector<uint8_t>;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)
static void be32(Buf& b, uint32_t v) { for (int i = 3; i >= 0; --i) b.push_back(uint8_t(v >> (8 * i))); }
static void be16(Buf& b, uint16_t v) { b.push_back(uint8_t(v >> 8)); b.push_back(uint8_t(v)); }
static void le32(Buf& b, uint32_t v) { for (int i = 0; i < 4; ++i) b.push_back(uint8_t(v >> (8 * i))); }

static Buf font_blob() {  // same synthetic font as wfnt_unit_test: 'A' (w3 h2 bx1 by4 adv5), U+00E9 (w2 h1 bx0 by1 adv3)
  Buf b(0x18, 0);
  b[0] = 'W'; b[1] = 'F'; b[2] = 'N'; b[3] = 'T'; b[8] = 4; b[0xc] = 2; b[0x14] = 0x18;
  le32(b, 'A'); for (uint8_t v : {4, 4, 3, 2, 1, 4, 5, 0}) b.push_back(v); le32(b, 0x40);
  le32(b, 0xC3A9); for (uint8_t v : {2, 2, 2, 1, 0, 1, 3, 0}) b.push_back(v); le32(b, 0x50);
  b.resize(0x60, 0);
  const uint8_t a[] = {0x1F, 0x20, 0x00, 0xA0};
  for (int i = 0; i < 4; ++i) b[0x40 + i] = a[i];
  b[0x50] = 0x8F;
  return b;
}

int main() {
  namespace afp = pes::afp;
  // Command: bits 1, 4, 5, 10, 18 -> char, shared word, pos, Q15 scale.
  Buf c1; be32(c1, 0x2 | 0x10 | 0x20 | 0x400 | 0x40000); be16(c1, 3); be16(c1, 10);
  be16(c1, 7); be16(c1, 0x20); be32(c1, 0x08000000); be32(c1, 19200); be32(c1, uint32_t(-10800)); be16(c1, 16384); be16(c1, uint16_t(-16384));
  auto k = afp::parse_command(c1);
  CHECK(k.place() && k.depth == 3 && k.end == 10 && k.char_id == 7 && k.name_off == 0x20 && k.raw_word == 0x08000000);
  CHECK(k.x == 1920 && k.y == -1080 && k.sx == 0.5 && k.sy == -0.5 && k.trailing == 0);
  // Bit 4 without bit 5: no shared word (the night-1 481 mismatches). Q10 scale.
  Buf c2; be32(c2, 0x2 | 0x10 | 0x100); be16(c2, 1); be16(c2, 1); be16(c2, 9); be16(c2, 0); be32(c2, 2048); be32(c2, 512);
  k = afp::parse_command(c2);
  CHECK(k.trailing == 0 && k.sx == 2 && k.sy == 0.5 && k.raw_word == 0);
  Buf bad = c2; bad.resize(bad.size() - 1);
  bool threw = false;
  try { afp::parse_command(bad); } catch (const afp::Error&) { threw = true; }
  CHECK(threw);

  // Display list: frame 0 places depth 1 (end 3) with a colour multiply, frame 1 moves it and resets colour (bit 3
  // with only bit 14: multiply back to identity), frame 3 is past its end.
  Buf p0; be32(p0, 0x2 | 0x8 | 0x2000); be16(p0, 1); be16(p0, 3); be16(p0, 5); be16(p0, 0); be32(p0, 0x80808080);
  Buf m1; be32(m1, 0x8 | 0x400 | 0x4000); be16(m1, 1); be16(m1, 3); be32(m1, 100); be32(m1, 200); be32(m1, 0x10203000);
  afp::Clip clip;
  clip.frame_count = 4;
  clip.frames = {{16, 0}, {16, 1}, {0, 2}, {0, 2}};
  clip.children = {{0x7f, p0}, {0x7f, m1}};
  auto d0 = afp::display_list(clip, 0);
  CHECK(d0.size() == 1 && d0[1].state.mul[0] == 0x80 && d0[1].state.x == 0 && d0[1].born == 0);
  auto d1 = afp::display_list(clip, 1);
  CHECK(d1.size() == 1 && d1[1].state.x == 10 && d1[1].state.y == 20 && d1[1].state.mul[3] == 255 && d1[1].state.add[1] == 0x20);
  CHECK(afp::display_list(clip, 2).size() == 1 && afp::display_list(clip, 3).empty() && afp::display_list(clip, 9).empty());

  // Label stops: a 10-frame clip with labels "in" at 1 and "wait" at 6 (stop scripts at frames 0, 5 and 9).
  afp::Clip lc;
  lc.frames.resize(10);
  lc.labels = {{1, 0, "in"}, {6, 0, "wait"}};
  using pes::ui::label_segment_frame;
  CHECK(label_segment_frame(lc, 0, {}) == 0 && label_segment_frame(lc, 7, {}) == 0);          // frame 0's segment holds
  CHECK(label_segment_frame(lc, 0, {"in"}) == 1 && label_segment_frame(lc, 3, {"in"}) == 4);
  CHECK(label_segment_frame(lc, 50, {"in"}) == 5);                                              // held before "wait"
  CHECK(label_segment_frame(lc, 2, {"wait"}) == 8 && label_segment_frame(lc, 50, {"wait"}) == 9);
  CHECK(label_segment_frame(lc, 50, {"other", "wait", "in"}) == 5);                             // the clip's first listed label

  // Text: "A" + U+00E9 + 'B' (missing) + invalid byte, white opaque, origin x 0, baseline 4, into 8 x 6.
  pes::wfnt::Font f(font_blob());
  Buf img(8 * 6 * 4, 0);
  auto r = pes::ui::draw_text(f, "A\xC3\xA9" "B\xFF", 0, 4, 0xFFFFFFFF, img.data(), 8, 6);
  CHECK(r.width == 8 && r.missing == 2);
  auto A = [&](int x, int y) { return img[(size_t(y) * 8 + x) * 4 + 3]; };
  CHECK(A(1, 0) == 17 && A(2, 0) == 255 && A(3, 0) == 34 && A(3, 1) == 170 && A(0, 0) == 0);
  CHECK(A(5, 3) == 136 && A(6, 3) == 255 && img[(3 * 8 + 6) * 4] == 255);
  CHECK(pes::ui::measure_text(f, "AA").width == 10);
  Buf small(2 * 2 * 4, 0);
  pes::ui::draw_text(f, "A", -1, 4, 0xFF0000FF, small.data(), 2, 2);   // third column clipped, no out-of-bounds write
  CHECK(small[3] == 17 && small[0] == 255 && small[7] == 255 && small[11] == 0);
  std::printf(failures ? "ui unit: FAILED\n" : "ui unit: ok\n");
  return failures ? 1 : 0;
}
