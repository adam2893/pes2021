// WFNT bitmap font reader (PES 2021 common/menu/font/*.bin). Format notes: private-reference/ui/night2_2026-11-28/report.md
// section 3 (confirmed on every glyph of 22 fonts). Little-endian. Header: "WFNT", +8 bpp, +9 max w, +10 max h, +11 flags
// (the last three probable), +0xC glyph count, +0x14 glyph table offset. Glyph record, 16 bytes: u32 code (UTF-8 bytes packed
// big-endian, table sorted ascending), u8 cell_w, cell_h, w, h, bearing_x, bearing_y, advance, 0, u32 data offset.
// 4-bit pixels: high nibble first, stride ceil(w/2), alpha = index * 17. 32-bit fonts parse but have no bitmap decoder.
#pragma once
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace pes::wfnt {

struct Error : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct Glyph {
  uint32_t code = 0;                    // UTF-8 bytes packed big-endian
  uint8_t cell_w = 0, cell_h = 0;       // padded cell (guess)
  uint8_t w = 0, h = 0;                 // pixels
  int8_t bearing_x = 0, bearing_y = 0;  // from the pen on the baseline to the left edge and up to the top; "_" lies below the baseline
  uint8_t advance = 0;
  uint32_t data_offset = 0;             // inside the WFNT blob
};

class Font {
 public:
  explicit Font(std::vector<uint8_t> blob);      // throws Error on bad magic or any out-of-range glyph data
  unsigned bpp() const { return bpp_; }
  const std::vector<Glyph>& glyphs() const { return glyphs_; }
  const Glyph* find(char32_t code_point) const;  // nullptr if absent
  // w*h alpha bytes (row-major). Throws Error for bpp != 4.
  std::vector<uint8_t> alpha(const Glyph& g) const;
  // w*h straight-alpha RGBA: white letters for 4-bit fonts, the stored colours for 32-bit ones (button pictures).
  std::vector<uint8_t> rgba(const Glyph& g) const;
 private:
  std::vector<uint8_t> blob_;
  unsigned bpp_ = 0;
  std::vector<Glyph> glyphs_;
};

// UTF-8 bytes of a code point packed big-endian (0 if not encodable).
uint32_t pack_utf8(char32_t cp);

// Raw .bin from the game (WESYS wrapper + entry container, or a bare WFNT): every WFNT entry as a Font.
std::vector<Font> parse_file(const uint8_t* data, size_t size);

}  // namespace pes::wfnt
