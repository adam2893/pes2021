// Player_InjuryCountdown: unit values, then (PES_PRIVATE set) probe 39 consecutive dumps: every player with
// +0x148 > 0 must show max(0, value - days) in the next dump. Days between dumps from run39.log DAY lines.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "team/injury.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  using pes::team::injury_countdown;
  CHECK(injury_countdown(7, 4) == 3);
  CHECK(injury_countdown(3, 3) == 0);
  CHECK(injury_countdown(2, 5) == 0);
  CHECK(injury_countdown(0, 1) == 0);
  CHECK(injury_countdown(9, 0) == 9);
  {  // FUN_14150F7D0 bands: the bound passed to Below and the list entry it selects
    struct Fake { unsigned last = 0, ret = 0; int calls = 0; unsigned below(unsigned n) { last = n; ++calls; return ret < n ? ret : n - 1; } };
    using pes::team::injury_type;
    Fake r;
    CHECK(injury_type(6, r) == 0 && r.calls == 0);
    r.ret = 1; CHECK(injury_type(7, r) == 4 && r.last == 2);
    r.ret = 0; CHECK(injury_type(13, r) == 2 && r.last == 2);
    r.ret = 3; CHECK(injury_type(14, r) == 5 && r.last == 4);
    r.ret = 2; CHECK(injury_type(20, r) == 6 && r.last == 4);
    r.ret = 2; CHECK(injury_type(21, r) == 7 && r.last == 3);
    r.ret = 1; CHECK(injury_type(60, r) == 5 && r.last == 3);
    r.ret = 1; CHECK(injury_type(61, r) == 7 && r.last == 2);
    r.ret = 1; CHECK(injury_type(150, r) == 8 && r.last == 2);
    r.ret = 1; CHECK(injury_type(201, r) == 9 && r.last == 2);
    CHECK(r.calls == 9);
  }
  const char* priv = std::getenv("PES_PRIVATE");
  if (priv && *priv) {
    const std::string dir = std::string(priv) + "/probe39/";
    std::ifstream log(dir + "run39.log");
    std::vector<int> days;
    for (std::string l; std::getline(log, l);)
      if (l.rfind("DAY day=", 0) == 0) days.push_back(std::atoi(l.c_str() + 8));
    int ok = 0, tried = 0;
    for (size_t k = 1; k + 1 <= 6 && k < days.size(); ++k) {  // dump k is taken at DAY n = k - 1
      const auto a = slurp(dir + "edit39_" + std::to_string(k) + ".bin"), b = slurp(dir + "edit39_" + std::to_string(k + 1) + ".bin");
      if (a.empty() || b.size() != a.size()) continue;
      const size_t n = (a[0xD0BCE8] | a[0xD0BCE9] << 8 | a[0xD0BCEA] << 16);
      for (size_t p = 0; p < n; ++p) {
        const int v = a[p * 0x17C + 0x148];
        if (v == 0) continue;
        ++tried;
        ok += injury_countdown(v, days[k] - days[k - 1]) == b[p * 0x17C + 0x148];
      }
    }
    std::printf("probe 39: injured players matching the next dump: %d of %d\n", ok, tried);
    CHECK(ok == tried);
  } else {
    std::printf("PES_PRIVATE unset: probe 39 check skipped\n");
  }
  std::printf(fails ? "FAILED\n" : "injury_countdown ok\n");
  return fails ? 1 : (priv && *priv) ? 0 : 77;  // 77: the probe 39 check did not run (reported as skipped)
}
