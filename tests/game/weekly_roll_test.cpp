// Weekly young-player roll against probe 40: for spans 3,5,6,9,10,13,14 the bounds the roll draws from the dump's
// state must equal the logged bounds (sites ending 1412de165) between the DAY lines. The span's state is the
// dump edit40_<n>, or edit40_<n+1> when that one fits (the dump was taken at the span's start or end).
// Needs PES_DATA (exe next to the data dir) and PES_PRIVATE; skips otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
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

static std::vector<uint32_t> bounds(const std::vector<uint8_t>& e, const std::vector<pes::team::YoungRollRow>& tab) {
  std::vector<uint32_t> tr;
  pes::competition::Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  rng.trace = &tr;
  const auto teams = pes::platform::load_roll_teams(e);
  pes::team::weekly_young_roll(teams, tab, rng);
  return tr;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto tab = pes::platform::read_young_roll_table(std::string(data) + "/../PES2021.exe");
  CHECK(tab.size() == 22);
  const std::string dir = std::string(priv) + "/probe40/";
  std::ifstream log(dir + "run40.log");
  if (!log) { std::printf("probe 40 log missing: skipped\n"); return 77; }
  std::vector<std::vector<uint32_t>> spans;
  for (std::string l; std::getline(log, l);) {
    if (!l.empty() && l.back() == 13) l.pop_back();
    if (l.rfind("DAY ", 0) == 0) spans.emplace_back();
    else if (l.rfind("B ", 0) == 0 && !spans.empty() && l.size() >= 9 && l.compare(l.size() - 9, 9, "1412de165") == 0)
      spans.back().push_back(uint32_t(std::stoul(l.substr(2))));
  }
  int ok = 0, tried = 0;
  for (size_t n : {3, 5, 6, 9, 10, 13, 14}) {
    if (n > spans.size()) continue;
    const auto& sp = spans[n - 1];
    auto a = slurp(dir + "edit40_" + std::to_string(n) + ".bin");
    if (a.empty()) { std::printf("probe 40 dump %zu missing: skipped\n", n); return 77; }
    ++tried;
    auto b = bounds(a, tab);
    if (b != sp) {
      auto a2 = slurp(dir + "edit40_" + std::to_string(n + 1) + ".bin");
      if (!a2.empty()) { auto b2 = bounds(a2, tab); if (b2 == sp) b = b2; }
    }
    const bool same = b == sp && !sp.empty();
    std::printf("span %zu: logged %zu draws, model %zu, equal %d\n", n, sp.size(), b.size(), int(same));
    ok += same;
  }
  std::printf("weekly roll bounds equal to the log: %d of %d spans\n", ok, tried);
  CHECK(tried == 7 && ok == tried);
  std::printf(fails ? "FAILED\n" : "weekly_roll ok\n");
  return fails ? 1 : 0;
}
