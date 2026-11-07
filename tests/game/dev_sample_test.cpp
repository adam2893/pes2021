// Daily development sample and record against probe 37 (ML day 74, edit37a.bin -> edit37b.bin): from the generator
// state at the sample's first draw (state logged at DAY, stepped through every earlier draw), the sample pass must
// draw the logged bounds in order, give the next dump's +0x155 for every visited player, and the record bytes
// +0x151..+0x154 of every stepped player. Needs PES_DATA and PES_PRIVATE; skips otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
static bool ends(const std::string& s, const char* e) {
  const std::string t(e);
  return s.size() >= t.size() && s.compare(s.size() - t.size(), t.size(), t) == 0;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe", dir = std::string(priv) + "/probe37/";
  const auto dt = pes::platform::read_dev_tables(exe);
  const auto rt = pes::platform::read_rating_tables(exe);
  CHECK(dt.complete());
  CHECK(rt.complete());
  const auto A = slurp(dir + "edit37a.bin"), B = slurp(dir + "edit37b.bin");
  std::ifstream log(dir + "run37.log");
  if (A.empty() || B.empty() || !log) { std::printf("probe 37 files missing: skipped\n"); return 77; }

  std::vector<std::string> L;
  for (std::string l; std::getline(log, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    L.push_back(l);
  }
  size_t i0 = 0;
  while (i0 < L.size() && L[i0].rfind("DAY day=74", 0) != 0) ++i0;
  CHECK(i0 + 1 < L.size());
  pes::competition::Xorshift128 rng;
  {
    std::istringstream st(L[i0 + 1].substr(2));
    for (auto& w : rng.s) { std::string h; st >> h; w = uint32_t(std::stoul(h, nullptr, 16)); }
  }
  std::vector<uint32_t> want;
  bool in_sample = false;
  for (size_t i = i0 + 2; i < L.size() && L[i].rfind("STOP", 0) != 0 && L[i].rfind("DAY ", 0) != 0; ++i) {
    const std::string& l = L[i];
    const bool b = l.rfind("B ", 0) == 0, n = l.rfind("N ", 0) == 0;
    if (!b && !n) continue;
    if (!in_sample && b && ends(l, "141328285")) in_sample = true;
    if (!in_sample) { rng.next(); continue; }  // draws before the sample pass only advance the generator
    if (b && (ends(l, "141328285") || ends(l, "14132890d") || ends(l, "14132895b"))) want.push_back(uint32_t(std::stoul(l.substr(2))));
  }
  std::vector<uint32_t> got;
  rng.trace = &got;
  const auto players = pes::platform::load_dev_players(A);
  const auto steps = pes::team::daily_dev_sample(players, dt, rt, rng);
  std::printf("draw bounds: %zu logged, %zu drawn, equal in order: %d\n", want.size(), got.size(), int(got == want));
  CHECK(want.size() == 594);
  CHECK(got == want);
  size_t ok155 = 0, okrec = 0, hits = 0;
  for (const auto& s : steps) {
    const size_t p = s.index * 0x17C;
    ok155 += B[p + 0x155] == s.progress;
    if (!s.stepped) continue;
    ++hits;
    bool same = true;
    for (size_t k = 0; k < 4; ++k) same = same && int(int8_t(B[p + 0x151 + k])) == s.record[k];
    okrec += same;
  }
  std::printf("+0x155 equal to the next dump: %zu of %zu; record bytes: %zu of %zu stepped\n", ok155, steps.size(), okrec, hits);
  CHECK(steps.size() == 465 && ok155 == 465);
  CHECK(hits == 145 && okrec == 145);
  std::printf(fails ? "FAILED\n" : "dev_sample ok\n");
  return fails ? 1 : 0;
}
