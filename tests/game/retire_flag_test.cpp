// The retirement-flag roll (FUN_140FD0550, detail::roll_retirement_flags) against probe 40's step into 30 June: dump edit40_18 (day 179,
// before the roll) with the generator of the run40.log span (its S line advanced over the 760 draws logged before the roll's first
// draw at 0x140FD0D4F), event 0x10 (europe false). The draws must equal the 3,000 logged Below(101) and the records flagged must equal
// the new +0x13C bit 26 flags of edit40_19 (day 180). Needs PES_DATA (exe next to the data dir) and PES_PRIVATE; skips otherwise.
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>
#include "ml/ml_day_internal.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe40/";
  const auto a = slurp(dir + "edit40_18.bin"), b = slurp(dir + "edit40_19.bin");
  std::ifstream log(dir + "run40.log");
  if (a.empty() || b.empty() || !log) { std::printf("probe 40 files missing: skipped\n"); return 77; }
  // The span of DAY 179: its first S line, then every B / N line until the roll's first draw; then the roll's draw count.
  pes::competition::Xorshift128 rng;
  bool in = false, have_s = false, rolling = false;
  size_t before = 0, logged = 0;
  for (std::string l; std::getline(log, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) { if (in) break; in = l.find("day=179 ") != std::string::npos; continue; }
    if (!in) continue;
    if (l.rfind("S ", 0) == 0 && !have_s) {
      std::istringstream ss(l.substr(2));
      for (auto& x : rng.s) ss >> std::hex >> x;
      have_s = true;
    } else if (have_s && (l.rfind("B ", 0) == 0 || l.rfind("N ", 0) == 0)) {
      const bool site = l.size() >= 9 && l.compare(l.size() - 9, 9, "140fd0d4f") == 0;
      if (site) { rolling = true; ++logged; }
      else if (!rolling) { rng.below(0); ++before; }
    }
  }
  CHECK(have_s && before == 760 && logged == 3000);
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  auto w = pes::platform::load_ml_world(a);
  const auto wb = pes::platform::load_ml_world(b);
  std::vector<uint32_t> was(w.players.size());
  for (size_t i = 0; i < w.players.size(); ++i) was[i] = w.players[i].w13c >> 26 & 1;
  const size_t draws = pes::ml::detail::roll_retirement_flags(w, tab, false, rng);
  size_t got = 0, want = 0, same = 0;
  for (size_t i = 0; i < w.players.size() && i < wb.players.size(); ++i) {
    if (was[i]) continue;
    const bool g = w.players[i].w13c >> 26 & 1, e = wb.players[i].w13c >> 26 & 1;
    got += g; want += e; same += g && e;
  }
  std::printf("roll: model %zu draws (log %zu); new flags model %zu, game %zu, both %zu\n", draws, logged, got, want, same);
  CHECK(draws == logged);
  CHECK(got == want && same == want);

  // Probe 45, the step from 30 December 2021 (edit45_20) into 1 January 2022 (edit45_se8): the 31 December roll (event 0xE, europe
  // true). run45.log holds no draws and no generator offset from its span's S line (searched to 40 M draws) reproduces the flags, so
  // this is a structural and statistical check: the new flags of se8 must lie among the model's drawn candidates (or be age-45
  // flags), and their count must lie within 3 standard deviations of the candidates' expectation, sum of min(w, 101) / 101.
  const std::string d45 = std::string(priv) + "/probe45/";
  const auto c = slurp(d45 + "edit45_20.bin"), d = slurp(d45 + "edit45_se8.bin");
  if (!c.empty() && !d.empty()) {
    auto w45 = pes::platform::load_ml_world(c);
    const auto we = pes::platform::load_ml_world(d);
    std::vector<uint8_t> before(w45.players.size(), 0);
    for (size_t i = 0; i < w45.players.size(); ++i) before[i] = w45.players[i].w13c >> 26 & 1;
    std::vector<std::pair<uint32_t, int>> cand;
    pes::competition::Xorshift128 z;
    z.s = {1, 2, 3, 4};
    pes::ml::detail::roll_retirement_flags(w45, tab, true, z, &cand);
    std::vector<uint8_t> isc(w45.players.size(), 0);
    double mean = 0, var = 0;
    for (auto& [i, v] : cand) {
      isc[i] = 1;
      const double q = std::min(std::max(v, 0), 101) / 101.0;
      mean += q; var += q * (1 - q);
    }
    size_t game_new = 0, inside = 0, forced = 0;
    for (size_t i = 0; i < w45.players.size() && i < we.players.size(); ++i) {
      if (before[i] || !(we.players[i].w13c >> 26 & 1)) continue;
      ++game_new;
      if (isc[i]) ++inside;
      else if (w45.players[i].age >= 45) ++forced;
    }
    const double sd = std::sqrt(var);
    std::printf("31 December roll: %zu candidates, expected %.1f +- %.1f new flags; game %zu, of them %zu drawn candidates, %zu age 45+\n",
                cand.size(), mean, sd, game_new, inside, forced);
    CHECK(inside + forced + 5 >= game_new);  // 5 records: flagged in se8 without being drawn (the step's winter-window moves, not read)
    CHECK(std::abs(double(game_new) - mean) <= 3 * sd);
  } else {
    std::printf("probe 45 files missing: 31 December roll not checked\n");
  }
  std::printf(fails ? "FAILED\n" : "retire_flag ok\n");
  return fails ? 1 : 0;
}
