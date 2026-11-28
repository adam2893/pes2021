// Data test over every WFNT font in the user's install (env PES_DATA = the Data folder; skips with 77 if unset).
// Fonts: common/menu/font/*.bin in dt00_x64.cpk and dt11_x64.cpk. Nothing is written out.
// Acceptance (report section 3; 23 fonts in the merged install: 22 four-bit plus ext, 32-bit): fonts parse, every glyph's data is in bounds (checked by the constructor), 4-bit glyphs decode,
// 'A', U+00E9 and a kanji are found in the large fonts. Per-font glyph counts are printed and compared to the pinned list.
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include "formats/cpk/cpk.h"
#include "formats/wfnt/wfnt.h"

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("wfnt_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  namespace wf = pes::wfnt;
  int fonts = 0, errors = 0, f4 = 0, f32 = 0, withA = 0, withE = 0, withKanji = 0;
  size_t decoded = 0;
  std::string counts;
  std::map<std::string, std::vector<wf::Font>> byPath;  // dt11 overrides dt00 (same path)
  for (const char* cn : {"dt00_x64", "dt11_x64"}) {
    auto a = pes::cpk::Archive::open(std::string(data) + "/" + cn + ".cpk");
    for (const auto& e : a.entries()) {
      const std::string p = e.path();
      if (p.rfind("common/menu/font/", 0) != 0 || p.size() < 4 || p.compare(p.size() - 4, 4, ".bin") != 0) continue;
      try {
        auto raw = a.extract(e);
        byPath[p] = wf::parse_file(raw.data(), raw.size());
      } catch (const std::exception& ex) { std::printf("%s: %s\n", p.c_str(), ex.what()); ++errors; }
    }
  }
  for (const auto& [p, list] : byPath) {
    try {
        for (const auto& f : list) {
          ++fonts;
          (f.bpp() == 4 ? f4 : f32)++;
          counts += std::to_string(f.glyphs().size()) + (f.bpp() == 4 ? " " : "x ");
          withA += f.find('A') != nullptr;
          withE += f.find(0xE9) != nullptr;
          withKanji += f.find(0x4E00) != nullptr;
          if (f.bpp() == 4)
            for (const auto& g : f.glyphs()) {
              if (f.alpha(g).size() != size_t(g.w) * g.h) ++errors;
              ++decoded;
            }
        }
    } catch (const std::exception& ex) { std::printf("%s: %s\n", p.c_str(), ex.what()); ++errors; }
  }
  std::printf("fonts %d (4-bit %d, 32-bit %d) errors %d glyphs decoded %zu\ncounts: %s\nwith A %d, e-acute %d, U+4E00 %d\n",
              fonts, f4, f32, errors, decoded, counts.c_str(), withA, withE, withKanji);
  const bool ok = errors == 0 && fonts == 23 && f32 == 1 && withA == 17 && withE == 6 && withKanji == 6 &&
                  counts == "14734 14734 95 95 95 95 95 95 95 95 95 95 139x 14584 14734 12 38 12 12 12 10 14734 8030 ";
  std::printf("wfnt golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
