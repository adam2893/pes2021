// Golden test: SHA-256 of the DDS bytes for real ftex entries, plus header fields, from the Python oracle.
// Usage: ftex_golden_test <golden_dir>   (data dir from env PES_DATA; skips with 77 if unset)
// entries.txt lines: stem \t path \t sha256(dds) \t format id \t width \t height \t mips
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "formats/cpk/cpk.h"
#include "formats/ftex/ftex.h"
#include "sha256.h"

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("ftex_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  if (argc < 2) { std::printf("usage: ftex_golden_test <golden_dir>\n"); return 2; }
  std::ifstream g(std::string(argv[1]) + "/entries.txt");
  int ok = 0, failures = 0;
  for (std::string l; std::getline(g, l);) {
    std::vector<std::string> f;
    std::stringstream ss(l);
    for (std::string x; std::getline(ss, x, '\t');) f.push_back(x);
    if (f.size() != 7) continue;
    try {
      auto a = pes::cpk::Archive::open(std::string(data) + "/" + f[0] + ".cpk");
      const pes::cpk::Entry* e = nullptr;
      for (const auto& c : a.entries()) if (c.path() == f[1]) { e = &c; break; }
      if (!e) { std::printf("%s: entry not found\n", f[1].c_str()); ++failures; continue; }
      auto raw = a.extract(*e);
      auto t = pes::ftex::parse(raw.data(), raw.size());
      auto dds = pes::ftex::to_dds(t);
      const bool same = sha256_hex(dds.data(), dds.size()) == f[2] && std::to_string(t.raw_format) == f[3] &&
                        std::to_string(t.width) == f[4] && std::to_string(t.height) == f[5] && std::to_string(t.mip_count) == f[6];
      if (same) ++ok; else { std::printf("%s: MISMATCH\n", f[1].c_str()); ++failures; }
    } catch (const std::exception& ex) {
      std::printf("%s: error: %s\n", f[1].c_str(), ex.what());
      ++failures;
    }
  }
  if (ok == 0 && failures == 0) { std::printf("entries.txt: no entries\n"); return 1; }
  std::printf("ftex golden: %d ok, %d failed\n", ok, failures);
  return failures ? 1 : 0;
}
