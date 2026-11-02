// Golden test: hashes of the listing and of each extracted file, for small real archives.
// Usage: cpk_golden_test <golden_dir>   (data dir from env PES_DATA; skips with 77 if unset)
// Golden files hold hashes only, produced by the independent Python oracle (tests/golden/cpk/README).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

#include "formats/cpk/cpk.h"
#include "sha256.h"

int main(int argc, char** argv) {
  const char* data = std::getenv("PES_DATA");
  if (!data || !*data) { std::printf("cpk_golden_test: skipped (PES_DATA not set)\n"); return 77; }
  if (argc < 2) { std::printf("usage: cpk_golden_test <golden_dir>\n"); return 2; }
  int failures = 0;
  for (const char* name : {"dt42_all", "dt18_all", "dt17_x64", "dt10_x64"}) {
    try {
      auto a = pes::cpk::Archive::open(std::string(data) + "/" + name + ".cpk");
      struct Row { std::string line; const pes::cpk::Entry* e; };
      std::vector<Row> rows;
      for (const auto& e : a.entries())
        rows.push_back({e.path() + "\t" + std::to_string(e.offset) + "\t" + std::to_string(e.stored_size) + "\t" +
                            std::to_string(e.extracted_size) + "\t" + (e.id < 0 ? "-" : std::to_string(e.id)) + "\n",
                        &e});
      std::sort(rows.begin(), rows.end(), [](const Row& x, const Row& y) { return x.line < y.line; });
      std::string listing;
      for (const auto& r : rows) listing += r.line;
      std::vector<std::string> got = {"entries " + std::to_string(rows.size()), "listing " + sha256_hex(listing)};
      for (const auto& r : rows) { auto b = a.extract(*r.e); got.push_back(sha256_hex(b.data(), b.size())); }

      std::ifstream g(std::string(argv[1]) + "/" + name + ".txt");
      std::vector<std::string> want;
      for (std::string l; std::getline(g, l);) want.push_back(l);
      if (want.empty()) { std::printf("%s: golden file missing\n", name); ++failures; continue; }
      size_t bad = 0;
      for (size_t i = 0; i < std::max(got.size(), want.size()); ++i)
        if (i >= got.size() || i >= want.size() || got[i] != want[i]) { if (!bad++) std::printf("%s: first mismatch at line %zu\n", name, i + 1); }
      if (bad) ++failures; else std::printf("%s: ok (%zu entries)\n", name, rows.size());
    } catch (const std::exception& ex) {
      std::printf("%s: error: %s\n", name, ex.what());
      ++failures;
    }
  }
  // Real CRILAYLA entries (the small archives above have none): "stem\tpath\tsha256" from the oracle.
  std::ifstream c(std::string(argv[1]) + "/crilayla.txt");
  int compressed = 0;
  for (std::string l; std::getline(c, l);) {
    const auto t1 = l.find('\t'), t2 = l.find('\t', t1 + 1);
    const std::string stem = l.substr(0, t1), path = l.substr(t1 + 1, t2 - t1 - 1), want = l.substr(t2 + 1);
    try {
      auto a = pes::cpk::Archive::open(std::string(data) + "/" + stem + ".cpk");
      const auto& es = a.entries();
      auto it = std::find_if(es.begin(), es.end(), [&](const pes::cpk::Entry& e) { return e.path() == path; });
      if (it == es.end() || it->stored_size == it->extracted_size) { std::printf("%s: not a compressed entry\n", path.c_str()); ++failures; continue; }
      auto b = a.extract(*it);
      if (sha256_hex(b.data(), b.size()) != want) { std::printf("%s: CRILAYLA mismatch\n", path.c_str()); ++failures; continue; }
      ++compressed;
    } catch (const std::exception& ex) {
      std::printf("%s: error: %s\n", path.c_str(), ex.what());
      ++failures;
    }
  }
  if (compressed == 0) { std::printf("crilayla.txt: no compressed entries checked\n"); ++failures; }
  else std::printf("crilayla: ok (%d real compressed entries)\n", compressed);
  return failures ? 1 : 0;
}
