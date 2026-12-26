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
//  F. The 5 August 2023 step (probe 114, dumps of 4 and 7 August; its own skip message without them): with the game's lists for regs 44, 46, 104 and
//     41, every record of keys 12 and 13 equals the game's in slot, round, date and sides, and regs 42, 43 and 45 are empty in both. From the
//     world alone through the day step: the four entrant sets equal the game's, reg 46's pots are in rating order as the game's, and the records fill the same slots.
//  G. The 5 August 2020 step itself (probe 115, dumps of 1 and 7 August; its own skip message without them): from the game's generator, the six
//     lists of keys 11 and 13 equal the game's in order (so the order inside every pot) and every record equals the game's, kick-off and
//     venue included (so the filing draws follow all the lists' draws).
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
#include "ml/season_run.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

struct Rec { int round; uint32_t date, home, away; int hour, minute, venue; bool night; };
static std::map<uint32_t, Rec> recs_of(const World& w, int reg) {
  std::map<uint32_t, Rec> v;
  for (const Match& m : w.matches) if (m.reg == reg) v[m.record] = {m.round, m.date, m.home, m.away, m.hour, m.minute, m.venue, m.night};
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
  CHECK(!tab.competitions.rounds(36).empty() && !tab.competitions.rounds(37).empty() && !tab.competitions.rounds(38).empty() && !tab.competitions.rounds(39).empty());
  const auto inc = tab.competitions.include_regs.find(11);
  CHECK(inc != tab.competitions.include_regs.end() && inc->second.size() == 19);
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
    CHECK(free_include_key(w, tab.competitions, 11) == r2.records_filed);
    for (const Match& m : w.matches) CHECK((m.reg & 0x3FF) < 36 || (m.reg & 0x3FF) > 40);
  }
  {  // D: include key 13 (reg 41 and its group children, the 5 August 2020 step) with the game's list: records and lists as in A
    const auto inc13 = tab.competitions.include_regs.find(13);
    CHECK(inc13 != tab.competitions.include_regs.end());
    CHECK(include_key_event_year(tab.competitions, 13, 2020) == 2020 && include_key_event_year(tab.competitions, 13, 2021) == 2020);
    CHECK(include_key_event_year(tab.competitions, 13, 2023) == 2019 && include_key_event_year(tab.competitions, 13, 2024) == 2019);  // fires in 2023, not 2024 (probe 114)
    CHECK(include_key_event_year(tab.competitions, 12, 2020) == 2019 && include_key_event_year(tab.competitions, 11, 2020) == 2016);
    const std::vector<uint32_t> g41 = G.reg_teams.at(41);
    CHECK(g41.size() == 24);
    World w = G;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    const auto r = build_include_keys(w, tab, {13}, 2020, rng, {{41, g41}});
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
  const auto d4 = slurp(std::string(priv) + "/probe114/out/edit114_20230804.bin"), d7 = slurp(std::string(priv) + "/probe114/out/edit114_20230807.bin");
  if (d4.empty() || d7.empty()) std::printf("F: probe 114 dumps missing: part F skipped\n");
  else {  // F
    const World before = pes::platform::load_ml_world(d4), after = pes::platform::load_ml_world(d7);
    std::vector<int> regs = tab.competitions.include_regs.at(12);
    regs.insert(regs.end(), tab.competitions.include_regs.at(13).begin(), tab.competitions.include_regs.at(13).end());
    auto same_slots = [&](const World& w, bool sides) {
      size_t ok = 0, n = 0;
      for (int id : regs) {
        if (!after.reg_words.count(id)) continue;
        const auto x = recs_of(w, id), y = recs_of(after, id);
        CHECK(x.size() == y.size());
        n += y.size();
        for (const auto& [slot, a] : y) {
          const auto it = x.find(slot);
          ok += it != x.end() && it->second.round == a.round && it->second.date == a.date && (!sides || (it->second.home == a.home && it->second.away == a.away));
        }
      }
      std::printf("F: %zu of %zu records equal (%s)\n", ok, n, sides ? "slot, round, date, sides; the game's lists" : "slot, round, date; the day step");
      CHECK(n == 92 && ok == n);  // 24 (reg 44) + 14 (46) + 18 (104) + 36 (41)
    };
    World w = before;
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    std::map<int, std::vector<uint32_t>> lists;
    for (int m : {41, 44, 46, 104}) lists[m] = after.reg_teams.at(m);
    build_include_keys(w, tab, {12, 13}, 2023, rng, lists);
    same_slots(w, true);

    w = before;
    run_until(w, tab, rng, after.date, {});
    same_slots(w, false);
    auto sorted = [](std::vector<uint32_t> v) { std::sort(v.begin(), v.end()); return v; };
    for (int m : {41, 44, 46, 104}) CHECK(sorted(w.reg_teams.at(m)) == sorted(after.reg_teams.at(m)));
    for (int m : {42, 43, 45}) CHECK((!w.reg_teams.count(m) || w.reg_teams.at(m).empty()) && recs_of(w, m).empty() && recs_of(after, m).empty());
    // Put back through the slot table, the game's list and ours are pots of 4 in team rating order (ties are random: the candidates are shuffled).
    const auto& slot = tab.competitions.pot_tables.at(14);
    const auto rating = season_team_keys(before, tab.development);
    for (const World* x : {&after, static_cast<const World*>(&w)}) {
      int lo[4] = {999, 999, 999, 999}, hi[4] = {-1, -1, -1, -1};
      const auto& l = x->reg_teams.at(46);
      for (size_t i = 0; i < l.size(); ++i) {
        const size_t pot = size_t(slot[i] - 1) / 4;
        lo[pot] = std::min(lo[pot], rating.at(l[i]));
        hi[pot] = std::max(hi[pot], rating.at(l[i]));
      }
      std::printf("F: reg 46 pot ratings %d-%d, %d-%d, %d-%d, %d-%d\n", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2], lo[3], hi[3]);
      for (int k = 0; k < 3; ++k) CHECK(lo[k] >= hi[k + 1]);
    }
  }
  const std::string p115 = std::string(priv) + "/probe115/out/edit115_t2n2w1s0_2020";
  const auto a1 = slurp(p115 + "0801.bin"), a7 = slurp(p115 + "0807.bin");
  if (a1.empty() || a7.empty()) std::printf("G: probe 115 dumps missing: part G skipped\n");
  else {  // G
    World w = pes::platform::load_ml_world(a1);
    const World after = pes::platform::load_ml_world(a7);
    pes::competition::Xorshift128 rng;
    rng.s = {0x26984ad6, 0x8d323a83, 0x88c429bd, 0x0f2b3b8f};  // the 1 August dump's generator
    for (int k = 0; k < 6397; ++k) rng.next();                 // to the draw's start (found by trying every position up to the 7 August state)
    build_include_keys(w, tab, {11, 13}, 2020, rng);
    size_t lists_ok = 0, recs_ok = 0, recs_n = 0, kick = 0;
    std::vector<int> regs = tab.competitions.include_regs.at(11);
    regs.insert(regs.end(), tab.competitions.include_regs.at(13).begin(), tab.competitions.include_regs.at(13).end());
    for (int m : {36, 37, 38, 39, 40, 41}) lists_ok += w.reg_teams[m] == after.reg_teams.at(m) && !after.reg_teams.at(m).empty();
    for (int id : regs) {
      const auto x = recs_of(w, id), y = recs_of(after, id);
      CHECK(x.size() == y.size());
      recs_n += y.size();
      for (const auto& [slot, g] : y) {
        const auto it = x.find(slot);
        recs_ok += it != x.end() && it->second.round == g.round && it->second.date == g.date && it->second.home == g.home && it->second.away == g.away;
        kick += it != x.end() && it->second.hour == g.hour && it->second.minute == g.minute && it->second.night == g.night && it->second.venue == g.venue;
      }
    }
    std::printf("G: %zu of %zu kick-off times and venues equal (the filing draws)\n", kick, recs_n);
    std::printf("G: %zu of 6 lists equal in order, %zu of %zu records equal (slot, round, date, sides)\n", lists_ok, recs_ok, recs_n);
    CHECK(lists_ok == 6 && recs_n > 300 && recs_ok == recs_n && kick == recs_n);
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
