// Stage UI-2, trial (UI-R1): takes a few original textures of every format out of the archives, still compressed. usage: textures_export <out file> <archive.cpk>...
// Output, repeated: format, width, height, levels, then per level its size and its bytes. Prints how often each format was seen in the sample. The output is game data: private-reference only.
#include <cstdio>
#include <fstream>
#include <map>

#include "formats/cpk/cpk.h"
#include "formats/ftex/ftex.h"

int main(int argc, char** argv) {
  static const char* const kNames[] = {"BGRA8", "R8", "BC1", "BC2", "BC3", "BC4", "BC5", "BC6H", "BC7", "RGBA16F", "RGBA32F", "RGB10A2", "RG11B10F"};
  if (argc < 3) return 2;
  std::ofstream f(argv[1], std::ios::binary);
  std::map<int, int> seen, kept;
  size_t refused = 0;
  for (int a = 2; a < argc; ++a) {
    const auto archive = pes::cpk::Archive::open(argv[a]);
    std::vector<const pes::cpk::Entry*> all;
    for (const auto& e : archive.entries()) if (e.name.size() > 5 && e.name.ends_with(".ftex")) all.push_back(&e);
    std::map<int, int> here;   // at most two of a format from one archive
    for (size_t i = 0, step = std::max<size_t>(1, all.size() / 250); i < all.size(); i += step) try {
      const auto data = archive.extract(*all[i]);
      const auto t = pes::ftex::parse(data.data(), data.size());
      const int k = int(t.format);
      ++seen[k];
      if (t.cube || t.depth > 1 || t.width < 256 || t.height < 256 || t.width > 2048 || t.height > 2048 || kept[k] >= 6 || here[k] >= 2) continue;
      ++kept[k]; ++here[k];
      const auto put = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
      put(uint32_t(k)); put(t.width); put(t.height); put(uint32_t(t.mips.size()));
      for (const auto& m : t.mips) put(uint32_t(m.size())), f.write(reinterpret_cast<const char*>(m.data()), std::streamsize(m.size()));
      std::printf("kept %s %ux%u, %zu levels\n", kNames[k], t.width, t.height, t.mips.size());
    } catch (const std::exception&) { ++refused; }
  }
  for (const auto& [k, n] : seen) std::printf("%s: %d in the sample\n", kNames[k], n);
  std::printf("%zu refused\n", refused);
}
