// League standings and the ICC entrant selection against probe 40 (EditData dumps in PES_PRIVATE/probe40, not in the
// repo). Dump 7 / 14 tables: reg 19 champion by head-to-head, reg 79 / 80 positions 3-6 by goal difference.
// The ICC groups of day 175 are checked in ml_day_replay_test (needs the log). Needs PES_PRIVATE; skips otherwise. Also a synthetic unit check of league_table.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "competition/standings.h"
#include "pc/editdata.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  using pes::competition::PlayedMatch;
  {  // 1 and 2 level on 7 points; 2 has the head-to-head (4 v 1), 1 has the better goal difference.
    const std::vector<PlayedMatch> m = {{1, 2, 0, 1}, {2, 1, 1, 1}, {1, 3, 5, 0}, {3, 1, 0, 1}, {2, 3, 1, 0}, {3, 2, 1, 0}};
    CHECK(pes::competition::league_table(m, true).front().team == 2);
    CHECK(pes::competition::league_table(m, false).front().team == 1);
  }
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv || !*priv) { std::printf("PES_PRIVATE unset: real-data part skipped\n"); return fails ? 1 : 77; }
  const std::string d = std::string(priv) + "/probe40/";
  const auto e7 = slurp(d + "edit40_7.bin"), e14 = slurp(d + "edit40_14.bin");
  if (e7.empty() || e14.empty()) { std::printf("probe 40 dumps missing: skipped\n"); return fails ? 1 : 77; }
  const auto w7 = pes::platform::load_ml_world(e7);
  CHECK(pes::ml::league_champion(pes::platform::load_ml_world(e14), 19) == 0x1B002B);
  const auto t79 = pes::ml::reg_table(w7, 79), t80 = pes::ml::reg_table(w7, 80);
  const uint32_t w79[] = {0x41500F2, 0x638104, 0x1B800F3, 0x5EC0F4}, w80[] = {0x5B0111, 0x5AC10D, 0x222C10E, 0x420118};
  CHECK(t79.size() >= 6 && t80.size() >= 6);
  for (size_t i = 0; i < 4 && t79.size() >= 6 && t80.size() >= 6; ++i) {
    CHECK(t79[2 + i].team == w79[i]);
    CHECK(t80[2 + i].team == w80[i]);
  }
  std::printf(fails ? "FAILED\n" : "standings_icc ok\n");
  return fails ? 1 : 0;
}
