// Synthetic tests (no game data): AFP 0x7f command parsing (field order, Q10/Q15, shared word, bit 3), display list
// place/modify/lifetime, the label segment rule, text layout (bearing, advance, UTF-8, missing letters, alignment, line
// break, margins) and the software raster (pixel centres, blending, clipping, masks).
#include <algorithm>
#include <cstdio>
#include <vector>

#include "formats/afp/movie.h"
#include "formats/wfnt/wfnt.h"
#include "ui/raster.h"
#include "ui/scene.h"
#include "ui/shared_parts.h"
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
  CHECK(k.x == 960 && k.y == -540 && k.sx == 0.5 && k.sy == -0.5 && k.trailing == 0);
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
  CHECK(d1.size() == 1 && d1[1].state.x == 5 && d1[1].state.y == 10 && d1[1].state.mul[3] == 255 && d1[1].state.add[1] == 0x20);
  CHECK(afp::display_list(clip, 2).size() == 1 && afp::display_list(clip, 3).empty() && afp::display_list(clip, 9).empty());
  // The last step of a movement carries only bit 2: position and scale are back to neutral. Without the bit they stay.
  Buf m2; be32(m2, 0x4 | 0x100 | 0x400); be16(m2, 1); be16(m2, 3); be32(m2, 512); be32(m2, 512); be32(m2, 100); be32(m2, 200);
  Buf m3; be32(m3, 0x8); be16(m3, 1); be16(m3, 3);
  Buf m4; be32(m4, 0x4 | 0x8); be16(m4, 1); be16(m4, 3);
  for (Buf* b : {&p0, &m2, &m3, &m4}) (*b)[7] = 9;   // depth 1 lives to frame 9
  clip.frames = {{16, 0}, {16, 1}, {16, 2}, {16, 3}};
  clip.children = {{0x7f, p0}, {0x7f, m2}, {0x7f, m3}, {0x7f, m4}};
  for (const uint32_t frame : {1u, 2u, 3u}) {
    const auto state = afp::display_list(clip, frame).at(1).state;
    CHECK(state.x == (frame < 3 ? 5 : 0) && state.y == (frame < 3 ? 10 : 0) && state.sx == (frame < 3 ? 0.5 : 1));
  }

  // Labels and scripts: a 10-frame clip with "in" at 1, "glow" at 4 and "wait" at 8.
  afp::Clip lc;
  lc.frames.resize(10);
  lc.labels = {{1, 0, "in"}, {4, 0, "glow"}, {8, 0, "wait"}};
  using Do = afp::FrameScript::Do;
  const auto shown = [&](const afp::FrameScripts& s, uint32_t age, const char* label) { return pes::ui::played(lc, s, age, label).frame; };
  CHECK(shown({}, 7, "") == 7 && shown({}, 10, "") == 0 && shown({}, 25, "in") == 6);                       // no script: round and round
  const afp::FrameScripts stops{{0, {Do::jump, "wait"}}, {3, {Do::stop, ""}}, {9, {Do::stop, ""}}};
  CHECK(shown(stops, 0, "in") == 1 && shown(stops, 2, "in") == 3 && shown(stops, 50, "in") == 3);
  CHECK(shown(stops, 0, "") == 8 && shown(stops, 50, "") == 9 && shown(stops, 50, "other") == 9);           // the first frame sends it to "wait"
  const afp::FrameScripts glow{{7, {Do::repeat, ""}}};                                             // passes the label, then 4 to 6 again and again
  CHECK(shown(glow, 3, "in") == 4 && shown(glow, 5, "in") == 6 && shown(glow, 6, "in") == 4 && shown(glow, 3000006, "in") == 4);
  CHECK(pes::ui::played(lc, glow, 6, "in").from == 4 && pes::ui::played(lc, glow, 6, "in").first == 1);
  CHECK(shown({{4, {Do::repeat, ""}}}, 5, "glow") == 4);                                              // sent to itself
  CHECK(shown({{4, {Do::other, ""}}, {6, {Do::stop, ""}}}, 9, "glow") == 6);                          // an unknown script plays on

  // Text: "A" + U+00E9 + 'B' (missing) + an invalid byte.
  using namespace pes::ui;
  const pes::wfnt::Font f(font_blob());
  const FontSource fonts = [&](int) { return &f; };
  const FontInfo& info = *font_info(kDefaultFont);
  TextStyle st;
  TextLayout t = layout_text("A\xC3\xA9" "B\xFF", 10, 0, 0, st, fonts);
  CHECK(t.missing == 2 && t.glyphs.size() == 2 && t.line_width.size() == 1 && t.line_width[0] == 8);
  CHECK(t.glyphs[0].x == 10 && t.glyphs[0].width == 5 && t.glyphs[1].x == 14 && t.glyphs[1].width == 4);   // bearing - margin
  CHECK(t.glyphs[0].y0 == float(info.baseline) - 5 && t.glyphs[0].y1 == float(info.baseline) - 1);
  st.edge.margin = 2;   // the wide margin: 3 + 4 = 7 becomes 8
  t = layout_text("A", 10, 0, 0, st, fonts);
  CHECK(t.glyphs[0].x == 9 && t.glyphs[0].width == 8);
  st.edge = {1, true};   // a shadow: the width even, one row more
  t = layout_text("A", 10, 0, 0, st, fonts);
  CHECK(t.glyphs[0].x == 10 && t.glyphs[0].width == 6 && t.glyphs[0].y1 == float(info.baseline));
  st = {};
  st.align = 2;
  // Whole units, counted from the box's left edge (captured: a digit of 13 ends 1 beyond a box of 55.05; two titles in a box of 351.04).
  CHECK(layout_text("AA", 0, 0, 100.05f, st, fonts).glyphs[0].x == 91);
  st.align = 1;
  CHECK(layout_text("AA", 0, 0, 100.05f, st, fonts).glyphs[0].x == 45);
  st.scale = 0.5f;   // another size than the font's own: around the middle of the box, 200 units of room, 95 of them on the left
  CHECK(layout_text("AA", 0, 0, 100, st, fonts).glyphs[0].x == 95 * 0.5f);
  st = {};
  t = layout_text("AA\nA", 0, 0, 0, st, fonts);
  CHECK(t.line_width.size() == 2 && t.glyphs[2].x == 0 && t.glyphs[2].y0 - t.glyphs[0].y0 == float(info.pitch));
  CHECK(layout_text("AAAA", 0, 0, 12, st, fonts).too_wide && !layout_text("AA", 0, 0, 12, st, fonts).too_wide);
  st.squeeze = true;   // 20 units into 12.05: the room is rounded up (the program calls ceilf), everything narrower by 13 / 20
  t = layout_text("AAAA", 0, 0, 12.05f, st, fonts);
  CHECK(!t.too_wide && t.glyphs[2].x == 10 * (13.0f / 20) && t.glyphs[2].width == 5 * (13.0f / 20));
  st = {};
  // A letter that is a picture keeps its width in a text made narrower; what follows moves on, and the line goes back by half of that in the middle.
  Buf pad(0x18, 0);
  pad[0] = 'W'; pad[1] = 'F'; pad[2] = 'N'; pad[3] = 'T'; pad[8] = 32; pad[0xc] = 1; pad[0x14] = 0x18;
  le32(pad, 0xEE8081); for (uint8_t v : {4, 4, 8, 1, 1, 1, 10, 0}) pad.push_back(v); le32(pad, 0x30);
  pad.resize(0x30 + 8 * 4, 255);
  const pes::wfnt::Font pictures(pad);
  const FontSource both = [&](int n) { return n == kDefaultFont ? &f : &pictures; };
  st.squeeze = true;   // 5 + 10 + 5 units into 10
  t = layout_text("A" + pad_text("\x11" "ka") + "A", 0, 0, 10, st, both);
  CHECK(t.missing == 0 && t.glyphs.size() == 3 && t.glyphs[0].x == 0 && t.glyphs[0].width == 2.5f);
  CHECK(t.glyphs[1].x == 2.5f && t.glyphs[1].width == 10 && t.glyphs[2].x == 12.5f);
  st.align = 1;
  CHECK(layout_text("A" + pad_text("\x11" "ka") + "A", 0, 0, 10, st, both).glyphs[2].x == 10);
  st = {};
  CHECK(pad_text("\x11" "kg \x11" "ta/\x11" "tb") == "\xEE\x80\x83 \xEE\x82\x87/\xEE\x82\x85");   // X, the cross up and down
  CHECK((wrapped_lines("AA\nA", 100, st, fonts) == std::vector<std::string>{"AA", "A"}));
  // Lines of words ('A' is 5 wide, a blank 3). A word whose blank does not fit goes on; the last one may stand out by a tenth and narrows all of them.
  Buf spaced = font_blob();
  std::rotate(spaced.begin() + 0x18, spaced.begin() + 0x28, spaced.begin() + 0x38);   // the letters stand in the order of their codes
  spaced[0x18] = ' '; spaced[0x19] = 0;
  const pes::wfnt::Font with_blank(spaced);
  const FontSource words = [&](int) { return &with_blank; };
  CHECK((wrapped_lines("AAA A A", 25, st, words) == std::vector<std::string>{"AAA ", "A A"}));      // 18 + 5 fit, their blank does not
  CHECK((wrapped_lines("AA AA A", 25, st, words) == std::vector<std::string>{"AA AA ", "A"}));      // no blank in the line's last 35 %: it ends there
  CHECK((wrapped_lines("AA AA AA", 26, st, words) == std::vector<std::string>{"AA AA ", "AA"}));
  CHECK((wrapped_lines("AA AA", 21, st, words) == std::vector<std::string>{"AA AA"}) && (wrapped_lines("AA AA", 20, st, words) == std::vector<std::string>{"AA ", "AA"}));
  st.wrap = true;
  t = layout_text("AA AA", 0, 0, 21, st, words);
  CHECK(!t.too_wide && t.glyphs[1].x == 5 * (21.0f / 23));
  st = {};
  t = layout_text("A\x11" "cf08833ffA\x11" "sA\x11" "qA", 0, 0, 0, st, fonts);   // colour codes take no room; 'q' is no code
  CHECK(t.glyphs.size() == 4 && t.missing == 1 && t.glyphs[1].x == 5 && t.line_width[0] == 20);
  CHECK(!t.glyphs[0].colour && t.glyphs[1].colour && t.glyphs[1].colour->r == 0xf0 && t.glyphs[1].colour->b == 0x33 && !t.glyphs[2].colour);

  t = layout_text("A\x11" "i1\nA\nAA A\x11" "i0\nA", 0, 0, 0, st, words);   // from the next line on: 24 units a step
  CHECK(t.missing == 0 && t.glyphs[0].x == 0 && t.glyphs[1].x == 24 && t.glyphs[2].x == 24 && t.glyphs[6].x == 0 && t.line_width[1] == 29);
  st.wrap = true;
  t = layout_text("\x11" "i1\nAAA A A", 0, 0, 49, st, words);   // a broken line keeps the place, and the room is so much smaller
  CHECK(t.line_width.size() == 3 && t.glyphs[4].x == 24);
  st = {};

  // Raster: a 2 x 1 picture, half transparent on the right, over nothing and over itself; cut at the canvas' edge.
  auto picture = std::make_shared<Image>();
  picture->width = 2; picture->height = 1; picture->bytes = {255, 0, 0, 255, 0, 255, 0, 128};
  const auto quad = [](std::shared_ptr<const Image> i, float x, float y, float w, float h, Mask m = Mask::none) {
    Draw d;
    d.image = std::move(i); d.mask = m;
    const Vertex a{x, y, 0, 0, {255, 255, 255, 255}}, b{x + w, y, 1, 0, {255, 255, 255, 255}},
        c{x, y + h, 0, 1, {255, 255, 255, 255}}, e{x + w, y + h, 1, 1, {255, 255, 255, 255}};
    d.vertices = {a, b, c, c, b, e};
    return d;
  };
  Canvas c(4, 2);
  rasterise({quad(picture, 1, 0, 2, 1), quad(picture, 3, 1, 2, 1)}, c);
  auto px = c.rgba8();
  const auto at = [&](int x, int y, int k) { return int(px[size_t(y * 4 + x) * 4 + size_t(k)]); };
  CHECK(at(0, 0, 3) == 0 && at(1, 0, 0) == 255 && at(1, 0, 3) == 255 && at(2, 0, 1) == 255 && at(2, 0, 3) == 128 && at(3, 0, 3) == 0);
  CHECK(at(3, 1, 0) == 255 && at(0, 1, 3) == 0);
  // A mask of 2 x 2 on the left: what is inside is drawn there only, and the mask itself is not seen.
  Canvas m(4, 2);
  rasterise({quad(nullptr, 0, 0, 2, 2, Mask::open), quad(nullptr, 1, 0, 3, 1, Mask::inside), quad(nullptr, 0, 0, 2, 2, Mask::close),
             quad(nullptr, 3, 1, 1, 1)}, m);
  px = m.rgba8();
  CHECK(at(0, 0, 3) == 0 && at(1, 0, 3) == 255 && at(2, 0, 3) == 0 && at(3, 1, 3) == 255 && at(0, 1, 3) == 0);
  // A panel that blurs, over the lower half of a screen that is white at the left and black at the right.
  Canvas blurred(480, 270);
  DrawList halves{quad(nullptr, 0, 0, 1920, 1080), quad(nullptr, 960, 0, 960, 1080), quad(nullptr, 0, 540, 1920, 540)};
  halves[1].mul[0] = halves[1].mul[1] = halves[1].mul[2] = 0;
  halves[2].softens = true;
  rasterise(halves, blurred, 0.25f);
  px = blurred.rgba8();
  const auto grey = [&](int x, int y) { return int(px[size_t(y * 480 + x) * 4]); };
  CHECK(grey(239, 100) == 255 && grey(240, 100) == 0);
  CHECK(grey(225, 200) == 255 && grey(239, 200) < 250 && grey(239, 200) > 128 && grey(240, 200) < 127 && grey(240, 200) > 5 && grey(254, 200) == 0);
  std::printf(failures ? "ui unit: FAILED\n" : "ui unit: ok\n");
  return failures ? 1 : 0;
}
