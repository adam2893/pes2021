// The World Cup qualifiers build (build_wc_qualifiers: regs 36 to 40, include key 11) against the 2022 cycle's state in probe 38 (edit38_1, 16 March 2021).
// The step itself (5 August 2020) is in no capture, so the dump holds its result: five lists, 12 + 30 + 90 + 40 + 40 group records. Skips (77) without
// PES_DATA / PES_PRIVATE or the file.
//
// Acceptance:
//  A. Given the game's five lists (fixed order), the build's records of every group child equal the game's in slot, round, date and sides
//     (the build frees the key's regulations first and files them again in include-table order into the lowest free slots), and the children's
//     lists are the game's equal slices.
//  B. From the world alone (entry keys 0..4, national ranking, squads): each master's entrant set equals the game's list (5 of 5 regulations), and
//     in each group the r-th team comes from the r-th rank block (the pot rule), as the game's lists do. The order inside a pot is random and not compared.
//  C. The build is repeatable (a second call from its own result files the same records) and free_include_key frees every record of key 11.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/ml_day.h"
#include "ml/season_build.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

struct Rec { int round; uint32_t date, home, away; };
static std::map<uint32_t, Rec> recs_of(const World& w, int reg) {
  std::map<uint32_t, Rec> v;
  for (const Match& m : w.matches) if (m.reg == reg) v[m.record] = {m.round, m.date, m.home, m.away};
  return v;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto dump = slurp(std::string(priv) + "/probe38/edit38_1.bin");
  if (dump.empty()) { std::printf("probe 38 file missing: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());
  CHECK(tab.date_cases.count(12) && tab.date_cases.count(13) && tab.date_cases.count(14) && tab.date_cases.count(15));
  const auto inc = tab.include_regs.find(11);
  CHECK(inc != tab.include_regs.end() && inc->second.size() == 19);
  const World G = pes::platform::load_ml_world(dump);

  std::map<int, std::vector<uint32_t>> game;  // the game's master lists
  for (int m = 36; m <= 40; ++m) game[m] = G.reg_teams.at(m);
  CHECK(game[36].size() == 32 && game[37].size() == 6 && game[38].size() == 10 && game[39].size() == 10 && game[40].size() == 10);

  {  // A
    World w = G;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    const auto r = build_wc_qualifiers(w, tab, 2020, rng, game);
    std::printf("A: freed %zu, lists %zu, regs filed %zu, records %zu, undated %zu\n", r.records_freed, r.lists_set, r.regs_filed, r.records_filed, r.undated);
    CHECK(r.undated == 0 && r.regs_filed == 14 && r.records_filed == 12 * 8 + 30 + 90 + 20 * 4);
    size_t regs_ok = 0, recs_ok = 0, recs_n = 0, lists_ok = 0;
    for (int id : inc->second) {
      if (w.reg_words.at(id).type != 1) continue;
      const auto a = recs_of(w, id), b = recs_of(G, id);
      size_t bad = a.size() == b.size() ? 0 : a.size() + b.size();
      if (!bad)
        for (auto ia = a.begin(), ib = b.begin(); ia != a.end(); ++ia, ++ib)
          bad += ia->first != ib->first || ia->second.round != ib->second.round || ia->second.date != ib->second.date || ia->second.home != ib->second.home || ia->second.away != ib->second.away;
      regs_ok += bad == 0;
      recs_n += b.size();
      recs_ok += b.size() - std::min(bad, b.size());
      lists_ok += w.reg_teams[id] == G.reg_teams.at(id);
      if (bad) std::printf("  A: reg %d: %zu of %zu records differ\n", id, bad, b.size());
    }
    std::printf("A: %zu of 14 group children equal (slot, round, date, sides), %zu of %zu records, %zu of 14 lists\n", regs_ok, recs_ok, recs_n, lists_ok);
    CHECK(regs_ok == 14 && lists_ok == 14);
    for (int m = 36; m <= 40; ++m) CHECK(w.reg_teams[m] == game[m]);
  }

  {  // B
    World w = G;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    size_t sets_ok = 0, pots_ok = 0, pots_n = 0;
    for (int m = 36; m <= 40; ++m) {
      const auto mine = wc_qualifier_entrants(w, m, rng);
      const auto& theirs = game[m];
      sets_ok += std::set<uint32_t>(mine.begin(), mine.end()) == std::set<uint32_t>(theirs.begin(), theirs.end()) && mine.size() == theirs.size();
      const size_t groups = G.reg_words.at(m).w304 >> 24 & 0x3F, per = theirs.size() / groups;
      for (size_t r = 0; r < per; ++r) {
        std::set<uint32_t> a, b;
        for (size_t g = 0; g < groups; ++g) { a.insert(mine[g * per + r]); b.insert(theirs[g * per + r]); }
        ++pots_n;
        pots_ok += a == b;
      }
    }
    std::printf("B: %zu of 5 entrant sets equal, %zu of %zu pots equal\n", sets_ok, pots_ok, pots_n);
    CHECK(sets_ok == 5 && pots_ok == pots_n);
  }

  {  // C
    World w = G;
    pes::competition::Xorshift128 rng;
    rng.s = {1u, 2u, 3u, 4u};
    const auto r1 = build_wc_qualifiers(w, tab, 2024, rng);
    const size_t n1 = w.matches.size();
    const auto r2 = build_wc_qualifiers(w, tab, 2024, rng);
    CHECK(r1.records_filed == r2.records_filed && r2.records_freed == r1.records_filed && w.matches.size() == n1 && r1.undated == 0);
    CHECK(r1.records_filed == 12 * 8 + 30 + 90 + 20 * 4);
    CHECK(free_include_key(w, tab, 11) == r2.records_filed);
    for (const Match& m : w.matches) CHECK((m.reg & 0x3FF) < 36 || (m.reg & 0x3FF) > 40);
  }
  {  // D: include key 13 (reg 41 and its group children, the 5 August 2020 step) with the game's list: records and lists as in A
    const auto inc13 = tab.include_regs.find(13);
    CHECK(inc13 != tab.include_regs.end());
    CHECK(include_key_event_year(tab, 13) == 2020 && include_key_event_year(tab, 12) == 2019 && include_key_event_year(tab, 11) == 2016);
    const std::vector<uint32_t> g41 = G.reg_teams.at(41);
    CHECK(g41.size() == 24);
    World w = G;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    const auto r = build_include_key(w, tab, 13, 2020, rng, {{41, g41}});
    size_t kids = 0, kids_ok = 0, recs_ok = 0, recs_n = 0;
    for (int id : inc13->second) {
      if (!w.reg_words.count(id) || w.reg_words.at(id).type != 1) continue;
      ++kids;
      const auto a = recs_of(w, id), b = recs_of(G, id);
      size_t bad = a.size() == b.size() ? 0 : a.size() + b.size();
      if (!bad)
        for (auto ia = a.begin(), ib = b.begin(); ia != a.end(); ++ia, ++ib)
          bad += ia->first != ib->first || ia->second.round != ib->second.round || ia->second.date != ib->second.date || ia->second.home != ib->second.home || ia->second.away != ib->second.away;
      recs_n += b.size();
      recs_ok += b.size() - std::min(bad, b.size());
      kids_ok += bad == 0 && w.reg_teams[id] == G.reg_teams.at(id);
      if (bad) std::printf("  D: reg %d: %zu of %zu records differ\n", id, bad, b.size());
    }
    std::printf("D: key 13: %zu of %zu group children equal (lists, records), %zu of %zu records, undated %zu\n", kids_ok, kids, recs_ok, recs_n, r.undated);
    CHECK(kids == 6 && kids_ok == 6 && recs_n == 36 && r.undated == 0 && w.reg_teams[41] == g41);
  }

  {  // E: key 13 from the world alone: reg 41's entrant set and pots equal the game's (the order inside a pot is random, not compared)
    World w = G;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    const auto mine = wc_qualifier_entrants(w, 41, rng);
    const auto& theirs = G.reg_teams.at(41);
    const bool set_ok = mine.size() == theirs.size() && std::set<uint32_t>(mine.begin(), mine.end()) == std::set<uint32_t>(theirs.begin(), theirs.end());
    const size_t groups = G.reg_words.at(41).w304 >> 24 & 0x3F, per = theirs.size() / groups;
    size_t pots_ok = 0;
    for (size_t q = 0; q < per && mine.size() == theirs.size(); ++q) {
      std::set<uint32_t> a, b;
      for (size_t g = 0; g < groups; ++g) { a.insert(mine[g * per + q]); b.insert(theirs[g * per + q]); }
      pots_ok += a == b;
    }
    std::printf("E: key 13: entrant set %s, %zu of %zu pots equal\n", set_ok ? "equal" : "differs", pots_ok, per);
    CHECK(set_ok && pots_ok == per);
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
