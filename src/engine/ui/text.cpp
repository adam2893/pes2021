#include "ui/text.h"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <string_view>
#include <utility>

namespace pes::ui {
namespace {

// Tables of the original (values read 2026-12-28; where they lie is recorded in db/seeds/data/ui1.tsv).
constexpr FontInfo kFonts[] = {
    {"wkm", -1, 31, 45}, {"ext", -1, 31, 45}, {"e00", -1, 0, 0}, {"e01", -1, 0, 0},
    {"e02", -1, 0, 0}, {"e03", -1, 0, 0}, {"e04", -1, 0, 0}, {"e05", -1, 0, 0},
    {"e06", -1, 0, 0}, {"e07", -1, 0, 0}, {"e08", -1, 0, 0}, {"e09", -1, 0, 0},
    {"psm", 1, 31, 45}, {"clm", 1, 31, 45}, {"elm", 1, 31, 45}, {"scm", 1, 31, 45},
    {"psm30p", 1, 0, 0}, {"alphabetLarge", 1, 31, 45}, {"matchBold", -1, 0, 0}, {"langsel", -1, 31, 45},
    {"plname", -1, 77, 45}, {"LPsm", 1, 42, 45}, {"LUcl", 1, 42, 45}, {"LUel", 1, 42, 45},
    {"LUsc", 1, 42, 45}, {"numMid", -1, 62, 45}, {"numExt", -1, 62, 45}, {"numSml", -1, 31, 45},
    {"numCard", -1, 30, 45}, {"numXl", -1, 78, 45}, {"matchBoldUcl", -1, 31, 45}, {"matchBoldUel", -1, 31, 45},
    {"matchBoldUsc", -1, 31, 45}, {"numMatch", -1, 78, 45}, {"numMatchUcl", -1, 78, 45}, {"numMatchUel", -1, 78, 45},
    {"numMatchUsc", -1, 78, 45}, {"match", 1, 78, 45}, {"matchUcl", 1, 78, 45}, {"matchUel", 1, 78, 45},
    {"matchUsc", 1, 78, 45}, {"XLPsm", -1, 78, 45}};

constexpr uint32_t kPalette[] = {   // 0xAABBGGRR
    0xff101010, 0xffffffff, 0xff934400, 0xff0c5bef, 0xffa65000, 0xfffff00a, 0xfffff00a, 0xfffff00a, 0xffffffff, 0xffffffff,
    0xffa5f201, 0xffa5f201, 0xffa5f201, 0xffa5f201, 0xffa5f201, 0xffa5f201, 0xffffffff, 0xff101010, 0xff6c6500, 0xff6c6500,
    0xff6c6500, 0xff6c6500, 0xff6c6500, 0xff6c6500, 0xff101010, 0xffffffff, 0xfffff00a, 0xfffff00a, 0xfffff00a, 0xfffff00a,
    0xfffff00a, 0xfffff00a, 0xffffffff, 0xff101010, 0xffada300, 0xffada300, 0xffada300, 0xff4747cc, 0xff5c43cb, 0xff1a64bb,
    0xff101010, 0xff707070, 0xffffffff, 0xff101010, 0xff251e76, 0xff101010, 0xffc2ff00, 0xff00ffae, 0xff00b0ff, 0xff303bff,
    0xff019fe5, 0xff353dd3, 0xffffffff, 0x50828282, 0xffffa800, 0xffffa800, 0xffffa800, 0xffffa800, 0xffffa800, 0xff0000ff,
    0xff00ffff, 0xffffffff, 0xff00ff00, 0xffff0000, 0xffff00ff, 0xffffff00, 0xff000000, 0xff00bfff, 0xff003a8c, 0xffcacc00,
    0xffff7f00, 0xfff5963c, 0xff1e1ed2, 0xff938e8e, 0xff8caa00, 0xff8caa00, 0xffffffff, 0xff8caa00, 0xff8caa00, 0x66240e1a};

constexpr int kFontColours[] = {0, 43, 61, 42, 1, 9, 17, 25, 33, 45, 73, 74, 75, 76};

// Codes in a text: 0x11 and a letter. 'c' and eight hexadecimal digits (red, green, blue, alpha; small letters) set the
// colour, 's' ends it (probable), 'i' and a digit set how far the lines after it are indented. The original has eleven more (pictures of buttons, spaces, sizes): not supported, false.
constexpr char kCode = 0x11;
bool read_code(std::string_view s, size_t& i, std::optional<Colour>& colour, int& indent) {
  const char kind = i + 1 < s.size() ? s[i + 1] : '\0';
  i += 2;
  if (kind == 's') { colour.reset(); return true; }
  if (kind == 'i') {   // 0x140E29A30: 24 units each
    const char c = i < s.size() ? s[i++] : '\0';
    indent = c >= '0' && c <= '9' ? 24 * (c - '0') : 0;
    return true;
  }
  if (kind != 'c' || i + 8 > s.size()) return false;
  uint8_t v[4] = {};
  for (size_t k = 0; k < 8; ++k, ++i) {
    const char c = s[i];
    v[k / 2] = uint8_t(v[k / 2] << 4 | (c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0));
  }
  colour = Colour{v[0], v[1], v[2], v[3]};
  return true;
}

// Next code point; returns 0xFFFFFFFF for an invalid sequence (one byte consumed).
char32_t next_cp(std::string_view s, size_t& i) {
  const auto b = [&](size_t k) { return uint8_t(s[k]); };
  const uint8_t c = b(i);
  int n = c < 0x80 ? 0 : (c >> 5) == 6 ? 1 : (c >> 4) == 14 ? 2 : (c >> 3) == 30 ? 3 : -1;
  if (n < 0 || i + n >= s.size()) { ++i; return 0xFFFFFFFF; }
  char32_t cp = n == 0 ? c : c & (0x3F >> n);
  for (int k = 1; k <= n; ++k) {
    if ((b(i + k) & 0xC0) != 0x80) { ++i; return 0xFFFFFFFF; }
    cp = cp << 6 | (b(i + k) & 0x3F);
  }
  i += n + 1;
  return cp;
}

// Brackets that close, signs that end a sentence, small kana (0x140E2B300).
bool may_begin_line(char32_t c) { return std::u32string_view(U",)>]}?!、。ーァィゥェォッャュョヮヵヶぁぃぅぇぉっゃゅょゎ）」").find(c) == std::u32string_view::npos; }

float round_pixel(float v) { return std::trunc(v + 0.5f); }   // what stands above the box (an accent on a capital) is rounded down with it

}  // namespace

const FontInfo* font_info(int number) { return number >= 0 && number < int(std::size(kFonts)) ? &kFonts[number] : nullptr; }

Colour palette(int id) {
  if (id < 0 || id >= int(std::size(kPalette))) return {255, 255, 255, 255};
  const uint32_t c = kPalette[id];
  return {uint8_t(c), uint8_t(c >> 8), uint8_t(c >> 16), uint8_t(c >> 24)};
}

int font_colour_id(int v) {
  const int id = v >= 0 && v < int(std::size(kFontColours)) ? kFontColours[v] : 0;
  return id == 33 ? 37 : id;   // 33 depends on the colour theme; 37 is the standard theme's (the only one modelled)
}

TextLayout layout_text(std::string_view s, float x, float y, float width, const TextStyle& st, const FontSource& fonts) {
  TextLayout out;
  const FontInfo* info = font_info(st.font);
  if (!info || !(st.scale > 0)) return out;
  struct Letter { const wfnt::Glyph* g; int font; std::optional<Colour> colour; };
  std::optional<Colour> colour;   // from a code in the text
  std::vector<std::vector<Letter>> lines(1);
  std::vector<int> widths(1, 0), starts(1, 0);   // starts: how far each line is indented, part of its width
  int indent = 0;
  out.line_start.push_back(0);
  const int room = width > 0 ? int(std::ceil(width / st.scale)) : 0;   // the original lays out in whole font units
  const bool wraps = st.wrap && room > 0;
  std::vector<Letter> word;
  int word_width = 0;
  size_t word_start = 0;
  char32_t word_first = 0;
  struct Break { size_t letters; int width; size_t start; };
  std::optional<Break> back;      // after the last blank in the later part of the line
  const auto new_line = [&](size_t start) { lines.emplace_back(); widths.push_back(indent); starts.push_back(indent); out.line_start.push_back(start); back.reset(); };
  // The last word before a line's end, or one that begins with a sign that no line may begin with, may stand out by a tenth; the text is made narrower then.
  const auto end_word = [&](bool last) {
    const int total = widths.back() + word_width;
    const bool stands_out = (last || !may_begin_line(word_first)) && float(room) / float(total) >= 0.9f;
    if (wraps && !word.empty() && !lines.back().empty() && total > room && !stands_out) new_line(word_start);
    lines.back().insert(lines.back().end(), word.begin(), word.end());
    widths.back() += word_width;
    word.clear();
    word_width = 0;
  };
  // A blank that does not fit takes the word before it to the next line, if a blank stands in the line's later part; otherwise the line ends in its place.
  const auto blank = [&](const Letter& l, size_t next) {
    const auto fits = [&] { return !wraps || lines.back().empty() || widths.back() + l.g->advance <= room; };
    if (!fits() && back) {
      const Break at = *back;
      auto& line = lines.back();
      std::vector<Letter> moved(line.begin() + std::ptrdiff_t(at.letters), line.end());
      line.resize(at.letters);
      const int moved_width = widths.back() - at.width;
      widths.back() = at.width;
      new_line(at.start);
      lines.back() = std::move(moved);
      widths.back() += moved_width;
    }
    if (!fits()) { new_line(next); return; }
    lines.back().push_back(l);
    widths.back() += l.g->advance;
    if (widths.back() >= int(float(room) * 0.65f)) back = Break{lines.back().size(), widths.back(), next};
  };
  for (size_t i = 0; i < s.size();) {
    if (word.empty()) word_start = i;
    if (s[i] == kCode) {
      if (i + 1 < s.size() && s[i + 1] == 'i') end_word(false);   // it still belongs to the line as it was
      if (!read_code(s, i, colour, indent)) ++out.missing;
      if (st.align) indent = 0;
      continue;
    }
    const char32_t cp = next_cp(s, i);
    if (cp == '\n') { end_word(true); new_line(i); continue; }
    Letter l{nullptr, st.font, colour};
    for (int hops = 0; cp != 0xFFFFFFFF && l.font >= 0 && hops < 4; ++hops) {
      if (const wfnt::Font* f = fonts(l.font); f && (l.g = f->find(cp))) break;
      l.font = font_info(l.font)->fallback;
    }
    if (!l.g) { ++out.missing; continue; }
    if (cp == ' ') { end_word(false); blank(l, i); continue; }
    if (word.empty()) word_first = cp;
    word.push_back(l);
    word_width += l.g->advance;
  }
  end_word(true);

  // Whole font units, scaled once: the original's order of arithmetic decides ties (75 units at 0.78 = 58.499996).
  // Heights are rounded within the text, not on the screen.
  const int pitch = st.pitch ? st.pitch : info->pitch;
  const int widest = *std::max_element(widths.begin(), widths.end());
  const bool over = room > 0 && widest > room, narrower = st.squeeze || st.wrap;
  out.too_wide = over && !narrower;
  const float narrow = over && narrower ? float(room) / float(widest) : 1;   // all lines alike
  // In a text made narrower a letter that is a picture (the buttons) keeps its width: what follows it moves on, and the line stays in its
  // place by the sum. The original takes the first two lines together there (0x140E28110: its list of lines begins with the second).
  const auto is_picture = [&](const Letter& l) { return fonts(l.font)->bpp() == 32; };
  std::vector<float> kept(lines.size(), 0);
  for (size_t n = 0; n < lines.size(); ++n)
    for (const Letter& l : lines[n]) if (narrow != 1 && is_picture(l)) kept[n] += float(l.g->advance) * (1 - narrow) * st.scale;
  if (lines.size() > 1) kept[0] = kept[1] = kept[0] + kept[1];
  const float tall = st.scale * st.high;
  float moved = 0;   // by the pictures before a letter
  for (size_t n = 0; n < lines.size(); ++n) {
    if (n != 1) moved = 0;
    const float shift = st.align == 1 ? kept[n] / 2 : st.align == 2 ? kept[n] : 0;
    const float line = float(widths[n]) * st.scale;
    out.line_width.push_back(line);
    float left = x;
    // The shift within the line is whole units (0x140E27F80). A line of the font's own size starts from the box's left edge (measured: 0.48
    // pixel apart in a box of 351.04); one of another size, or one made narrower, lies around the middle or ends at the right edge.
    if (st.align == 1 || st.align == 2) {
      if (st.scale * narrow != 1) left += (width - float(room) * st.scale) / (st.align == 1 ? 2 : 1);
      left += (st.align == 1 ? std::floor(float(room - widths[n]) / 2) : float(room - widths[n])) * st.scale;
    }
    const float fixed = st.align == 1 ? x + width / 2 : st.align == 2 ? x + width : x;   // what stays in its place
    const int baseline = info->baseline + int(n) * pitch;
    int pen = starts[n];
    for (const Letter& l : lines[n]) {
      const wfnt::Glyph& g = *l.g;
      if (g.w && g.h) {
        const int top = baseline - g.bearing_y - st.edge.margin;
        out.glyphs.push_back({l.g, l.font, fixed + (left + float(pen + g.bearing_x - st.edge.margin) * st.scale - fixed) * narrow + moved - shift, y + round_pixel(float(top) * tall),
                              y + round_pixel(float(top + letter_height(g, st.edge)) * tall), float(letter_width(g, st.edge)) * st.scale * (is_picture(l) ? 1 : narrow), l.colour});
      }
      if (narrow != 1 && is_picture(l)) moved += float(g.advance) * (1 - narrow) * st.scale;
      pen += g.advance;
    }
  }
  return out;
}

std::vector<std::string> wrapped_lines(std::string_view s, float width, TextStyle st, const FontSource& fonts) {
  st.wrap = true;
  const auto starts = layout_text(s, 0, 0, width, st, fonts).line_start;
  std::vector<std::string> out;
  for (size_t i = 0; i < starts.size(); ++i) {
    std::string_view line = s.substr(starts[i], (i + 1 < starts.size() ? starts[i + 1] : s.size()) - starts[i]);
    if (line.ends_with('\n')) line.remove_suffix(1);
    out.emplace_back(line);
  }
  return out;
}

}  // namespace pes::ui
