#include "ui/text.h"

namespace pes::ui {
namespace {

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

TextRun run(const wfnt::Font& f, std::string_view s, int x, int base, uint32_t col, uint8_t* dst, int w, int h) {
  TextRun r;
  const unsigned cr = col >> 24, cg = col >> 16 & 255, cb = col >> 8 & 255, ca = col & 255;
  for (size_t i = 0; i < s.size();) {
    const char32_t cp = next_cp(s, i);
    const wfnt::Glyph* g = cp == 0xFFFFFFFF ? nullptr : f.find(cp);
    if (!g) { ++r.missing; continue; }
    if (dst && g->w && g->h) {
      const auto a = f.alpha(*g);
      const int gx = x + r.width + g->bearing_x, gy = base - g->bearing_y;
      for (int yy = 0; yy < g->h; ++yy)
        for (int xx = 0; xx < g->w; ++xx) {
          const int px = gx + xx, py = gy + yy;
          if (px < 0 || py < 0 || px >= w || py >= h) continue;
          const unsigned sa = a[size_t(yy) * g->w + xx] * ca / 255;
          if (!sa) continue;
          uint8_t* d = dst + (size_t(py) * w + px) * 4;
          const unsigned da = d[3], oa = sa + da * (255 - sa) / 255;
          const auto mix = [&](unsigned sc, unsigned dc) { return uint8_t((sc * sa + dc * da * (255 - sa) / 255) / oa); };
          d[0] = mix(cr, d[0]); d[1] = mix(cg, d[1]); d[2] = mix(cb, d[2]); d[3] = uint8_t(oa);
        }
    }
    r.width += g->advance;
  }
  return r;
}

}  // namespace

TextRun draw_text(const wfnt::Font& f, std::string_view s, int x, int base, uint32_t col, uint8_t* dst, int w, int h) {
  return run(f, s, x, base, col, dst, w, h);
}
TextRun measure_text(const wfnt::Font& f, std::string_view s) { return run(f, s, 0, 0, 0, nullptr, 0, 0); }

}  // namespace pes::ui
