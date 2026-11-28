// Data test over every AFP menu package in the user's install (env PES_DATA = the Data folder; skips with 77 if unset).
// Packages: common/menu/**/*.bin in dt00_x64.cpk and dt11_x64.cpk (afp-format note section 1). Nothing is written out.
// Acceptance (notes sections 11-13): 847 textures decode to exact length, 874/874 movies walk to B, 2,925 tag-0x83
// name offsets land at string starts. Expected counts are asserted; measured counts are printed.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "formats/afp/afp.h"
#include "formats/cpk/cpk.h"

int main() {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("afp_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  namespace afp = pes::afp;
  int files = 0, packages = 0, other = 0, errors = 0;
  int textures = 0, tex_ok = 0, movies = 0, walked = 0, tags = 0, t83 = 0, t83_ok = 0;
  int fmt[4] = {};  // 0x15, 0x16, 0x18, 0x1a
  for (const char* cn : {"dt00_x64", "dt11_x64"}) {
    auto a = pes::cpk::Archive::open(std::string(data) + "/" + cn + ".cpk");
    for (const auto& e : a.entries()) {
      const std::string p = e.path();
      if (p.rfind("common/menu/", 0) != 0 || p.size() < 4 || p.compare(p.size() - 4, 4, ".bin") != 0) continue;
      ++files;
      try {
        auto raw = a.extract(e);
        auto un = afp::unwrap(raw.data(), raw.size());
        bool pkg = false;
        for (const auto& ce : afp::parse_container(un)) {
          if (ce.size < 4 || std::memcmp(&un[ce.offset], "TXP2", 4) != 0) { ++other; continue; }
          pkg = true;
          afp::Package pk(std::vector<uint8_t>(un.begin() + ce.offset, un.begin() + ce.offset + ce.size));
          for (size_t i = 0; i < pk.texture_records.size(); ++i) {
            ++textures;
            try {
              auto t = pk.decode_texture(i);
              const size_t bs = t.format == 0x16 ? 8 : 16;
              if (t.rgba.size() == size_t(t.width) * t.height * 4 && (t.format == 0x15 || (t.width % 4 == 0 && t.height % 4 == 0 && bs))) ++tex_ok;
              ++fmt[t.format == 0x15 ? 0 : t.format == 0x16 ? 1 : t.format == 0x18 ? 2 : 3];
            } catch (const std::exception& ex) { std::printf("%s tex%zu: %s\n", p.c_str(), i, ex.what()); ++errors; }
          }
          for (const auto& m : pk.movies) {
            ++movies; ++walked; tags += int(m.tags.size());  // construction already required a clean walk
            auto plain = pk.name_blob(m);
            for (const auto& t : m.tags) {
              if (t.id != 0x83) continue;
              ++t83;
              const uint8_t* q = pk.span(t.offset, t.size).data();
              if (t.size == 8 && afp::is_string_start(plain, size_t(q[6] << 8 | q[7]))) ++t83_ok;
            }
          }
        }
        if (pkg) ++packages;
      } catch (const std::exception& ex) { std::printf("%s: %s\n", p.c_str(), ex.what()); ++errors; }
    }
  }
  std::printf("files %d packages %d non-package entries %d errors %d\n", files, packages, other, errors);
  std::printf("textures %d exact %d (0x15 %d, 0x16 %d, 0x18 %d, 0x1a %d)\n", textures, tex_ok, fmt[0], fmt[1], fmt[2], fmt[3]);
  std::printf("movies %d walked %d top-level tags %d; 0x83 %d at string start %d\n", movies, walked, tags, t83, t83_ok);
  const bool ok = errors == 0 && packages == 692 && textures == 847 && tex_ok == 847 && movies == 874 && walked == 874 &&
                  tags == 21067 && t83 == 2925 && t83_ok == 2925 && fmt[0] == 427 && fmt[1] == 34 && fmt[2] == 38 && fmt[3] == 348;
  std::printf("afp golden: %s\n", ok ? "ok" : "FAILED");
  return ok ? 0 : 1;
}
