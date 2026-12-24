// Whole CPU match sim against probe 36: from each logged match state, simulating the match must give the state
// logged at the next match (same ML day, no other draws between). The matches of day 75 are in the dump of day 76 with their lineup entries:
// player, 90 minutes, goals, assists, rating and position group of all 22 must be equal. Needs PES_DATA (exe rating tables) and
// PES_PRIVATE (the private-reference directory with probe36/run36.log, edit36.bin, edit36b.bin); skips otherwise.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "match/match_day.h"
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
  const auto tables = pes::platform::read_rating_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tables.complete());
  const std::string dir = std::string(priv) + "/probe36/";
  std::map<int, std::vector<uint8_t>> dumps = {{75, slurp(dir + "edit36.bin")}, {76, slurp(dir + "edit36b.bin")}};
  if (dumps[75].empty() || dumps[76].empty()) { std::printf("probe 36 dumps missing: skipped\n"); return 77; }

  struct M { uint64_t ptr; std::array<uint32_t, 4> s; uint32_t home, away; int day = -1; std::vector<uint32_t> bounds; };
  std::vector<M> ms;
  uint64_t base = 0;
  std::ifstream log(dir + "run36.log");
  std::vector<std::string> L;
  for (std::string l; std::getline(log, l);) L.push_back(l);
  const std::regex day_re("day=(\\d+)");
  for (size_t i = 0; i < L.size(); ++i) {
    const std::string& l = L[i];
    if (!base && l.rfind("DUMP ", 0) == 0) base = std::stoull(l.substr(l.find("edit=") + 5), nullptr, 16);
    if (l.rfind("LU ", 0) == 0 && !ms.empty() && ms.back().day < 0) {
      std::smatch m;
      if (std::regex_search(l, m, day_re)) ms.back().day = std::stoi(m[1]);
    }
    if (l.rfind("B ", 0) == 0 && !ms.empty()) {
      ms.back().bounds.push_back(uint32_t(std::stoul(l.substr(2))));
      continue;
    }
    if (l.rfind("M ", 0) == 0 && i + 3 < L.size()) {
      M m;
      m.ptr = std::stoull(l.substr(2), nullptr, 16);
      std::istringstream st(L[i + 1].substr(2));
      for (auto& w : m.s) { std::string h; st >> h; w = uint32_t(std::stoul(h, nullptr, 16)); }
      std::string hexs;
      for (size_t k = i + 2; k <= i + 3; ++k) {
        std::string r = L[k].substr(L[k].find("  ") + 2, 49);
        for (char c : r) if (std::isxdigit(static_cast<unsigned char>(c))) hexs += c;
      }
      auto rd = [&](size_t off) { return uint32_t(std::stoul(hexs.substr(2 * off, 8), nullptr, 16)); };
      auto le = [](uint32_t x) { return ((x & 0xff) << 24) | ((x & 0xff00) << 8) | ((x >> 8) & 0xff00) | (x >> 24); };
      m.home = le(rd(0x14));
      m.away = le(rd(0x18));
      ms.push_back(m);
    }
  }
  int entries = 0, entries_ok = 0, scored = 0;
  int ok = 0, tried = 0, user = 0, bound_ok = 0, bound_tried = 0;
  for (size_t i = 0; i + 1 < ms.size(); ++i) {
    const M& m = ms[i];
    if (!dumps.count(m.day) || ms[i + 1].day != m.day) continue;
    const auto& E = dumps[m.day];
    const auto h = pes::platform::load_sim_team(E, m.home), a = pes::platform::load_sim_team(E, m.away);
    if (!h.cpu || !a.cpu) { ++user; continue; }
    pes::competition::Xorshift128 rng;
    rng.s = m.s;
    std::vector<uint32_t> trace;
    rng.trace = &trace;
    const auto out = pes::match::sim_cpu_match(h, a, pes::platform::load_tie_rules(E, size_t(m.ptr - base)), tables, rng);
    if (m.day == 75) {
      const auto& D = dumps[76];
      const auto rd = [](const std::vector<uint8_t>& e, size_t o, size_t n) { uint64_t v = 0; for (size_t k = n; k--;) v = v << 8 | e[o + k]; return v; };
      const size_t rec = size_t(m.ptr - base);
      CHECK(rd(D, rec + 4, 4) >> 30 & 1);
      for (int side = 0; side < 2; ++side) {
        const auto& xi = side ? out.xi_away : out.xi_home;
        const auto& st = side ? out.stats_away : out.stats_home;
        CHECK(xi.size() == 11 && st.size() == 11);
        for (size_t k = 0; k < xi.size(); ++k) {
          const size_t l = rec + 0x24 + 16 * (17 * size_t(side) + k);
          const uint64_t fl = rd(D, l + 0xC, 4);
          const uint64_t ref = rd(E, 0xADF4BC + ((side ? m.away : m.home) & 0x3FFF) * 0x690 + 0x14C + 8 * size_t(xi[k]), 8);  // the team record's squad
          const pes::match::EntryStats got{uint8_t(D[l + 8]), uint8_t(D[l + 9]), uint8_t(fl >> 7 & 0x7F), uint8_t(fl >> 14 & 0xF)};
          ++entries;
          entries_ok += rd(D, l, 8) == ref && got == st[k] && (fl & 0x7F) == 90 && (fl >> 22 & 1);
          scored += st[k].goals + st[k].assists;
        }
      }
    }
    ++tried;
    ok += rng.s == ms[i + 1].s;
    // Bounds: the log holds every draw until its 15000 cap; a match counts when its logged draws are complete.
    if (m.bounds.size() >= trace.size() && !ms[i + 1].bounds.empty()) {
      ++bound_tried;
      bound_ok += std::equal(trace.begin(), trace.end(), m.bounds.begin());
    }
  }
  std::printf("CPU matches (days 75, 76): state after the sim equals the next match's state: %d of %d (user matches %d)\n",
              ok, tried, user);
  std::printf("draw bounds equal to the log, draw by draw: %d of %d\n", bound_ok, bound_tried);
  std::printf("lineup entries of day 75 equal to the dump of day 76: %d of %d (%d goals and assists)\n", entries_ok, entries, scored);
  CHECK(entries == 132 && entries_ok == entries && scored == 27);  // six matches
  CHECK(tried >= 40 && ok >= tried - 3);  // the last match of a day is followed by other systems' draws
  CHECK(bound_tried >= 40 && bound_ok == bound_tried);
  // A side with no lineup (an idle user club that ran out of players) must not crash the scorer pick (found by the idle audit, October 2024).
  {
    pes::match::SimTeam none, one, full;
    one.roster.resize(1);
    one.cpu = false;  // a user club: the lineup is its slot table, which points past a 1-player roster
    for (size_t k = 0; k < 11; ++k) one.slots[k] = uint8_t(20 + k);
    none = one;
    none.roster.clear();
    full.roster.resize(16);
    pes::competition::Xorshift128 r;
    r.s = {123456789u, 362436069u, 521288629u, 88675123u};
    pes::competition::TieRules rules;
    int goals = 0;
    for (int k = 0; k < 300; ++k) {
      goals += sim_cpu_match(none, full, rules, tables, r).goals.home + sim_cpu_match(full, none, rules, tables, r).goals.away + sim_cpu_match(one, full, rules, tables, r).goals.home;
      (void)sim_cpu_match(none, none, rules, tables, r);
    }
    std::printf("empty-side sims survived, %d goals by the thin sides\n", goals);
  }
  std::printf(fails ? "FAILED\n" : "match_day ok\n");
  return fails ? 1 : 0;
}
