// Text of the menus: which font and colour a layout's number means, and where each letter stands.
// Rules read from the program and fitted to captures of the original (2026-12-28, FINDINGS):
//   letter box = (bearing_x - m, -(bearing_y + m), w + 2m, h + 2m) x scale from the pen on the baseline, m = the empty
//   margin around the letter; the pen moves by advance x scale; first baseline = top + baseline x scale; next line + pitch x
//   scale; the letter box's top and bottom are rounded to whole pixels, left and right are not. The room of a line is the
//   box's width in font units, rounded up; a centred line is centred in it in whole units.
// Lines are broken as the original does it for languages with blanks between words (0x140E2A920, 0x140E29B30; the rules for Japanese and Chinese are
// not here). A text with a line that is still too wide is made narrower as a whole, by room / its widest line: around the middle of the box for a
// centred text (fitted to a capture of 2026-12-29, 30 letters within 0.005 pixel), around the left edge for one that begins there (a capture of the
// mailbox, 360 letters), and around the right edge for the others (assumed).
// shortcut: the layouts' WidthOver 2 (the last line that fits ends in "...") is not there; layout_text reports such a text. Upgrade when a screen needs it.
#pragma once
#include <compare>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "formats/wfnt/wfnt.h"

namespace pes::ui {

struct FontInfo {
  const char* file;   // name inside the font package, without the language ending
  int fallback;       // font asked for letters this one does not have, -1 = none
  int baseline, pitch;
};
constexpr int kDefaultFont = 12;              // layout number 0 means the language's default font
const FontInfo* font_info(int number);        // nullptr for a number the original does not have

struct Colour { uint8_t r = 0, g = 0, b = 0, a = 255; };
Colour palette(int id);                       // the original's list of interface colours; white if out of range
int font_colour_id(int layout_value);         // FontColor of a layout -> palette id
constexpr int kFocusedText = 74;              // palette id of the text of a focused choice
constexpr int kDialogTitle = 33;              // of a dialog's title: black in every capture; the layouts' own number gives this one or, by the colour theme, another

// The box of a letter: its picture and the margin on both sides. With the wide margin the width is even (seen on every
// such letter of the captures; the code that rounds has not been read).
// The empty pixels around a letter; `shadow`: it has a dark copy one pixel below (the layouts' Decoration 1). Decorated letters have an even width.
struct Edge {
  int margin = 1;
  bool shadow = false;
  auto operator<=>(const Edge&) const = default;
};
inline int letter_width(const wfnt::Glyph& g, Edge e) { const int w = g.w + 2 * e.margin; return e.margin == 2 || e.shadow ? w + (w & 1) : w; }
inline int letter_height(const wfnt::Glyph& g, Edge e) { return g.h + 2 * e.margin + e.shadow; }

struct PlacedGlyph { const wfnt::Glyph* glyph; int font; float x, y0, y1, width; std::optional<Colour> colour; };   // x, y0 = the letter box's corner

struct TextStyle {
  int font = kDefaultFont;
  float scale = 1;
  int align = 0;        // 0 left, 1 centre, 2 right
  bool wrap = false;
  bool squeeze = false; // a line that is too wide makes the text narrower; always so with wrap
  int pitch = 0;        // units from line to line, 0 = the font's; the layouts' FontPitch 1 = 42
  Edge edge;            // of the letters
  float high = 1;       // the heights' scale beside `scale`: of a part that is higher or lower than wide
};
struct TextLayout {
  std::vector<PlacedGlyph> glyphs;   // also the blank ones the fonts have a picture for, as the original draws them
  std::vector<float> line_width;     // stage pixels, before squeezing
  std::vector<size_t> line_start;    // where each line begins in the text, in bytes
  int missing = 0;                   // code points no font of the chain has
  bool too_wide = false;             // a line does not fit its box (see the shortcut above)
};
using FontSource = std::function<const wfnt::Font*(int number)>;   // nullptr = not available
// Lays out UTF-8 text in a box whose top left is (x, y); width <= 0 = no limit. '\n' starts a new line.
TextLayout layout_text(std::string_view utf8, float x, float y, float width, const TextStyle& style, const FontSource& fonts);

// The lines a text falls into in a box of that width, for the screens that keep one part for each line.
std::vector<std::string> wrapped_lines(std::string_view utf8, float width, TextStyle style, const FontSource& fonts);

}  // namespace pes::ui
