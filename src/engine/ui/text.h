// WFNT text blitter: UTF-8 string -> glyph alpha coverage composited into a caller RGBA8 buffer.
// Glyph metrics from private-reference/ui/night2_2026-11-28/report.md section 3 (confirmed): the glyph's top-left is
// (pen + bearing_x, baseline - bearing_y), the pen advances by `advance`. No kerning (none found in the format).
#pragma once
#include <cstdint>
#include <string_view>

#include "formats/wfnt/wfnt.h"

namespace pes::ui {

struct TextRun {
  int width = 0;     // pen advance in pixels
  int missing = 0;   // code points with no glyph (skipped, no advance)
};

// Decodes UTF-8 (invalid bytes count as missing). dst: w*h*4 bytes, straight-alpha RGBA, row-major.
// colour: 0xRRGGBBAA. Source-over compositing; pixels outside the buffer are clipped.
TextRun draw_text(const wfnt::Font& font, std::string_view utf8, int x, int baseline, uint32_t colour,
                  uint8_t* dst, int w, int h);

// Pen advance of the string without drawing.
TextRun measure_text(const wfnt::Font& font, std::string_view utf8);

}  // namespace pes::ui
