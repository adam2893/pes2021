// Records of the next-season continental competitions (src/game/ml: make_group_stage, make_playoff and the Club World
// Cup filing in run_day). Season 1's 2021 records of probe 38 (the groups of regs 9 and 15, the four playoff ties of
// reg 8) are rebuilt from their own entrant lists and compared with the game's; the Club World Cup of 28 November 2021
// is created by run_day from probe 45's dump 5 and compared with dump 6.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>

#include "ml/ml_day.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}
static bool same(const pes::ml::Match& a, const pes::ml::Match& b, bool with_record = true) {
  return (!with_record || a.record == b.record) && a.reg == b.reg && a.round == b.round && a.date == b.date && a.home == b.home && a.away == b.away &&
         a.rules.leg == b.rules.leg && a.rules.penalties == b.rules.penalties && a.rules.extra_time == b.rules.extra_time &&
         a.rules.away_goals == b.rules.away_goals;
}
// Records of the children (k << 10) | base, k = 1..n, in record order.
static std::vector<pes::ml::Match> children(const pes::ml::World& w, int base, int n) {
  std::vector<pes::ml::Match> out;
  for (const auto& m : w.matches)
    if (m.reg >= 1024 && (m.reg & 0x3FF) == base && (m.reg >> 10) <= n) out.push_back(m);
  return out;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto d38 = slurp(std::string(priv) + "/probe38/edit38_1.bin");
  const auto d5 = slurp(std::string(priv) + "/probe45/edit45_5.bin"), d6 = slurp(std::string(priv) + "/probe45/edit45_6.bin");
  if (d38.empty() || d5.empty() || d6.empty()) { std::printf("dumps missing: skipped\n"); return 77; }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());

  // Season 1's records, rebuilt.
  {
    auto w = pes::platform::load_ml_world(d38);
    for (auto [base, groups, dates] : {std::tuple<int, int, const std::vector<pes::competition::RoundDate>*>{9, 8, &tab.competitions.rounds(9)},
                                       {15, 8, &tab.competitions.rounds(15)}}) {
      const auto want = children(w, base, groups);
      std::vector<uint32_t> order;
      for (int k = 1; k <= groups; ++k) order.insert(order.end(), w.reg_teams[(k << 10) | base].begin(), w.reg_teams[(k << 10) | base].end());
      pes::ml::World v = w;
      pes::ml::make_group_stage(v, base, order, *dates);
      const auto got = children(v, base, groups);
      size_t eq = 0;
      for (size_t i = 0; i < got.size() && i < want.size(); ++i) eq += same(got[i], want[i]);
      for (size_t i = 0, shown = 0; i < got.size() && i < want.size() && shown < 3; ++i)
        if (!same(got[i], want[i])) {
          ++shown;
          std::printf("  [%zu] got rec %u reg %d round %d date %08x h %08x a %08x leg %d | want rec %u reg %d round %d date %08x h %08x a %08x leg %d\n", i, got[i].record, got[i].reg, got[i].round, got[i].date, got[i].home, got[i].away, got[i].rules.leg, want[i].record, want[i].reg, want[i].round, want[i].date, want[i].home, want[i].away, want[i].rules.leg);
        }
      std::printf("reg %d groups: %zu of %zu records equal the game's\n", base, eq, want.size());
      CHECK(want.size() == 96 && got.size() == 96 && eq == 96);
    }
    const auto want = children(w, 8, 4);
    std::vector<uint32_t> order;
    for (int k = 1; k <= 4; ++k) order.insert(order.end(), w.reg_teams[(k << 10) | 8].begin(), w.reg_teams[(k << 10) | 8].end());
    pes::ml::World v = w;
    pes::ml::make_playoff(v, order, tab.competitions.rounds(8));
    const auto got = children(v, 8, 4);
    size_t eq = 0;
    for (size_t i = 0; i < got.size() && i < want.size(); ++i) eq += same(got[i], want[i]);
    std::printf("reg 8 playoff: %zu of %zu records equal the game's\n", eq, want.size());
    CHECK(want.size() == 8 && got.size() == 8 && eq == 8);
  }
  // The Club World Cup, created by the step that starts on 28 November 2021.
  {
    auto w = pes::platform::load_ml_world(d5);
    const auto g = pes::platform::load_ml_world(d6);
    // The Libertadores final is played in this step and gives an entrant: the game's result stands in for a simulated one.
    for (auto& m : w.matches)
      if (m.reg == 10 && m.round == 0x35) {
        m = *std::find_if(g.matches.begin(), g.matches.end(), [&](const auto& x) { return x.record == m.record; });
        m.played = true;
      }
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    pes::ml::DayReport r;
    pes::ml::run_day(w, tab, rng, &r, {});
    std::vector<pes::ml::Match> want, got;
    for (const auto& m : g.matches) if (m.reg == 1) want.push_back(m);
    for (const auto& m : w.matches) if (m.reg == 1) got.push_back(m);
    size_t eq = 0;
    for (size_t i = 0; i < got.size() && i < want.size(); ++i) {
      eq += same(got[i], want[i]);
      if (!same(got[i], want[i]))
        std::printf("  [%zu] got rec %u round %d date %08x h %08x a %08x leg %d | want rec %u round %d date %08x h %08x a %08x leg %d\n", i, got[i].record, got[i].round, got[i].date, got[i].home, got[i].away, got[i].rules.leg, want[i].record, want[i].round, want[i].date, want[i].home, want[i].away, want[i].rules.leg);
    }
    std::printf("Club World Cup: created %zu, %zu of %zu records equal dump 6 (cwc_created %zu)\n", r.cwc_created, eq, want.size(), size_t(r.cwc_created));
    CHECK(r.cwc_created == 1 && want.size() == 4 && got.size() == 4 && eq == 4);
  }
  if (fails) { std::printf("%d failure(s)\n", fails); return 1; }
  std::printf("ok\n");
  return 0;
}
