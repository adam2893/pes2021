// K6: the creation BuildSeason against probe 58 (Arsenal, 1 July 2020): the include vector BuildSeason received (IDS lines of run58.log)
// from the BuildSeason-entry World. Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "ml/season_creation.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe58/edit58_bs.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  std::ifstream lg(std::string(priv) + "/probe58/run58.log");
  if (e.empty() || !lg) { std::printf("probe 58 missing: skipped\n"); return 77; }
  // The logged include vector: "IDS n=<n>" then dw lines (address, then up to 8 u16 words in hex).
  std::vector<int> want;
  size_t n = 0;
  for (std::string l; std::getline(lg, l);) {
    if (l.rfind("IDS n=", 0) == 0) { n = std::stoul(l.substr(6)); continue; }
    if (n && want.size() < n && l.size() > 20 && l[8] == '`') {
      std::istringstream in(l.substr(l.find(' ')));
      for (std::string w; in >> w && want.size() < n;) want.push_back(std::stoi(w, nullptr, 16));
    }
  }
  const ml::World w = platform::load_ml_world(e);
  const auto t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const auto got = ml::creation_build_regs(w, t);
  std::printf("include vector: logged %zu, built %zu, %s\n", want.size(), got.size(), got == want ? "equal" : "DIFFERENT");
  CHECK(want.size() == 91 && got == want);
  if (got != want)
    for (size_t i = 0; i < std::max(got.size(), want.size()); ++i)
      if (i >= got.size() || i >= want.size() || got[i] != want[i]) { std::printf("first difference at %zu\n", i); break; }
  std::printf(fails ? "FAILED\n" : "season_creation ok\n");
  return fails ? 1 : 0;
}
