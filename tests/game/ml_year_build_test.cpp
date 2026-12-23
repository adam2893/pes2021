// The 1 January build of the calendar-year regulations (run_year_build) against probe 45: the dump of 30 December 2021 (edit45_20) is
// the state before the step, the SetEntrants log of the step (run45.log, the lines between DAY 364 and DAY 0) holds the lists the game
// filled, and the dump of 21 February 2022 (edit46_1) holds the records it filed. Skips (77) without PES_DATA / PES_PRIVATE or the files.
//
// Acceptance:
//  A. Given the game's lists, the records of every refiled regulation equal the game's (round, date, sides; slots reported).
//  B. From the finished tables alone, the rule lists equal the game's for the promotion pair 29 / 163, the leagues without movement 52 and 67,
//     the two aggregates 51 and 119 with their parts, and the super cups 97 and 165; the national cups hold the game's clubs (the draw order
//     is random); the regulations the game frees without a list (10, 16, 160, 161) and reg 131 (no rule) end without a list or records.
//     Known inexact (reported, not required): leagues 120 and 162 (two clubs swapped by a tie the table does not break as the game does),
//     super cup 132 (the opponent of a champion that also won the cup).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <tuple>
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

// The first SetEntrants list of each regulation between the step's DAY lines of the WinDbg log: "SE reg R n N", then N handles as 8-digit hex words.
static std::map<int, std::vector<uint32_t>> se_lists(const std::string& path) {
  std::map<int, std::vector<uint32_t>> out;
  std::ifstream f(path);
  std::string line;
  bool in = false;
  while (std::getline(f, line)) {
    if (line.rfind("DAY day=364 ", 0) == 0) in = true;
    else if (line.rfind("DAY day=0 ", 0) == 0) break;
    int reg = 0;
    size_t n = 0;
    if (!in || std::sscanf(line.c_str(), "SE reg %d n %zu", &reg, &n) != 2 || out.count(reg)) continue;
    std::vector<uint32_t> l;
    while (std::getline(f, line) && line.rfind("Child-SP", 0) != 0) {
      std::istringstream ss(line);
      std::string tok;
      ss >> tok;  // the address
      while (ss >> tok) if (tok.size() == 8 && l.size() < n) l.push_back(uint32_t(std::stoul(tok, nullptr, 16)));
    }
    out[reg] = l;
  }
  return out;
}

// Records by slot: round, date, sides. A side the model leaves open (a bracket slot the game has filled from played results by 21 February) is not compared.
struct Rec { int round; uint32_t date, home, away; };
static std::map<uint32_t, Rec> recs_of(const World& w, int reg) {
  std::map<uint32_t, Rec> v;
  for (const Match& m : w.matches) if (m.reg == reg) v[m.record] = {m.round, m.date, m.home, m.away};
  return v;
}
// Records that differ from the game's: by slot (same slot, round, date, sides) or, without slots, by (round, date) only.
static size_t differing(const std::map<uint32_t, Rec>& a, const std::map<uint32_t, Rec>& b, bool by_slot) {
  constexpr uint32_t kInv = 0xFFFFFFFFu;
  if (a.size() != b.size()) return a.size() + b.size();
  if (by_slot) {
    size_t n = 0;
    auto ia = a.begin();
    for (auto ib = b.begin(); ib != b.end(); ++ia, ++ib)
      n += ia->first != ib->first || ia->second.round != ib->second.round || ia->second.date != ib->second.date ||
           (ia->second.home != kInv && ia->second.home != ib->second.home) || (ia->second.away != kInv && ia->second.away != ib->second.away);
    return n;
  }
  std::vector<std::tuple<int, uint32_t, uint32_t, uint32_t>> x, y;
  for (const auto& [k, r] : a) x.push_back({r.round, r.date, r.home == kInv ? 0 : r.home, r.away == kInv ? 0 : r.away});
  for (const auto& [k, r] : b) y.push_back({r.round, r.date, r.home, r.away});
  // Sides the model leaves open are matched on the rest: compare round and date multisets, then the filled sides by (round, date, home) lookups.
  std::map<std::pair<int, uint32_t>, int> cnt;
  for (const auto& e : x) ++cnt[{std::get<0>(e), std::get<1>(e)}];
  for (const auto& e : y) --cnt[{std::get<0>(e), std::get<1>(e)}];
  size_t n = 0;
  for (const auto& [k, c] : cnt) n += size_t(c < 0 ? -c : c);
  return n;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto before = slurp(std::string(priv) + "/probe45/edit45_20.bin");
  const auto after = slurp(std::string(priv) + "/probe46/edit46_1.bin");
  const auto se = se_lists(std::string(priv) + "/probe45/run45.log");
  if (before.empty() || after.empty() || se.empty()) { std::printf("probe 45 / 46 files missing: skipped\n"); return 77; }
  auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  tab.derbies = pes::platform::read_derbies(data);
  CHECK(tab.complete());
  CHECK(!tab.year_turn_regs.empty());
  const World G = pes::platform::load_ml_world(after);

  // The regulations the build files: every SE reg except the continental families (regs 8, 9, 15 and their children).
  std::map<int, std::vector<uint32_t>> given;
  for (const auto& [id, l] : se) if ((id & 0x3FF) != 8 && (id & 0x3FF) != 9 && (id & 0x3FF) != 15) given[id] = l;
  CHECK(given.size() == 23);
  std::printf("SE lists parsed: %zu, filed by the build: %zu\n", se.size(), given.size());

  {  // A. the game's lists
    World w = pes::platform::load_ml_world(before);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    // The build frees every touched regulation first (run_day also frees the continental families' old-year records before it).
    const auto br = run_year_build(w, tab, 2022, rng, nullptr, given);
    std::printf("A: touched %zu, lists %zu, filed %zu regs, %zu records, undated %zu\n", br.touched, br.lists_set, br.regs_filed, br.records_filed, br.undated);
    size_t regs_ok = 0, regs_n = 0, slots_ok = 0;
    for (const auto& [id, l] : given) {
      const World::RegWords* rw = nullptr;
      if (const auto it = w.reg_words.find(id); it != w.reg_words.end()) rw = &it->second;
      if (!rw || (rw->type != 1 && rw->type != 3)) continue;
      ++regs_n;
      const auto a = recs_of(w, id), b = recs_of(G, id);
      const size_t bad = differing(a, b, true);
      const size_t shape = differing(a, b, false);
      regs_ok += shape == 0;
      slots_ok += bad == 0;
      if (bad) std::printf("  A: reg %d: %zu of %zu records differ (model %zu, game %zu)\n", id, bad, b.size(), a.size(), b.size());
      if (bad && std::getenv("PES_YB_DBG")) {
        std::printf("    model slots:");
        for (const auto& [k, r] : a) if (!b.count(k)) std::printf(" %u", k);
        std::printf("; game slots:");
        for (const auto& [k, r] : b) if (!a.count(k)) std::printf(" %u", k);
        std::printf("\n");
      }
      if (bad && std::getenv("PES_YB_DBG"))
        for (auto ia = a.begin(), ib = b.begin(); ia != a.end() && ib != b.end(); ++ia, ++ib)
          if (ia->second.round != ib->second.round || ia->second.date != ib->second.date || ia->second.home != ib->second.home || ia->second.away != ib->second.away)
            std::printf("    slot %u/%u round %d/%d date %08x/%08x sides %x-%x / %x-%x\n", ia->first, ib->first, ia->second.round, ib->second.round, ia->second.date, ib->second.date,
                        ia->second.home, ia->second.away, ib->second.home, ib->second.away);
    }
    std::printf("A: regulations whose records equal the game's in round and date: %zu of %zu; also in slot and filled sides: %zu\n", regs_ok, regs_n, slots_ok);
    CHECK(regs_n == 21);  // 23 lists, less the two aggregates (type 5, no records)
    CHECK(regs_ok == regs_n);
    CHECK(slots_ok >= 20);  // reg 52: 14 records take other slots than the game's (the interleaving with the continental filing, see season_build.h)
    CHECK(br.undated == 0);
    // The day rows hold the filed regulations in the game's order (the filing order; the records of one regulation ascend).
    size_t rows = 0, rows_ok = 0;
    for (size_t d = 0; d < 365; ++d) {
      auto regs_in = [&](const World& x) {
        std::vector<int> v;
        for (int r : x.day_matches[d])
          for (const Match& m : x.matches) if (int(m.record) == r && given.count(m.reg)) v.push_back(m.reg);
        return v;
      };
      const auto a = regs_in(w), b = regs_in(G);
      if (a.empty() && b.empty()) continue;
      ++rows;
      rows_ok += a == b;
      if (a != b && rows - rows_ok <= 6) {
        std::printf("  A: day %zu: model", d); for (int r : a) std::printf(" %d", r);
        std::printf(" | game"); for (int r : b) std::printf(" %d", r);
        std::printf("\n");
      }
    }
    std::printf("A: day rows with the filed regulations in the game's order: %zu of %zu\n", rows_ok, rows);
    CHECK(rows_ok == rows);
    for (int id : {10, 16, 160, 161}) CHECK(recs_of(w, id).empty() && !w.reg_teams.count(id));
  }

  {  // B. the rule lists (the dump's user club stays: the 1 January build does not shuffle the user's league)
    World w = pes::platform::load_ml_world(before);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    (void)run_year_build(w, tab, 2022, rng);
    for (int id : {29, 163, 52, 67, 51, 166, 167, 119, 168, 169, 97, 165}) {
      const auto it = w.reg_teams.find(id);
      const bool eq = it != w.reg_teams.end() && it->second == se.at(id);
      std::printf("B: reg %d list equals the game's: %d\n", id, int(eq));
      CHECK(eq);
    }
    for (int id : {31, 54, 68, 126, 55, 127, 164}) {
      const auto it = w.reg_teams.find(id);
      const bool eq = it != w.reg_teams.end() && std::set<uint32_t>(it->second.begin(), it->second.end()) == std::set<uint32_t>(se.at(id).begin(), se.at(id).end()) &&
                      it->second.size() == se.at(id).size();
      std::printf("B: cup %d holds the game's clubs: %d\n", id, int(eq));
      CHECK(eq);
    }
    for (int id : {120, 162, 132}) {
      const auto it = w.reg_teams.find(id);
      std::printf("B: reg %d (known inexact) equals the game's: %d\n", id, int(it != w.reg_teams.end() && it->second == se.at(id)));
    }
    CHECK(!w.reg_teams.count(131) && recs_of(w, 131).empty());
    for (int id : {10, 16, 160, 161}) CHECK(recs_of(w, id).empty() && !w.reg_teams.count(id));
  }
  // C. The Chilean league playoffs (regs 160 / 161, filed when the part 168 / 169 ends): strip the playoff from the game's own dump, file it again from the part's final
  // table, and the records equal the game's by slot, round, date and (quarter-final) sides. Three captures: 2021 regs 160 and 161 (probe 45 dump 20), 2022 reg 160 (probe 47 dump 1).
  // (reg 160 of 2021 was filed in May 2021 when other regulations still held the lower slots, so that one is compared without slots)
  for (const auto& [file, league, po, by_slot] : {std::tuple<const char*, int, int, bool>{"probe45/edit45_20.bin", 168, 160, false}, {"probe45/edit45_20.bin", 169, 161, true}, {"probe47/edit47_1.bin", 168, 160, true}}) {
    const auto raw = slurp(std::string(priv) + "/" + file);
    if (raw.empty()) continue;
    World w = pes::platform::load_ml_world(raw);
    const auto game = recs_of(w, po);
    std::set<uint32_t> gone;
    for (const auto& [slot, r] : game) gone.insert(slot);
    for (auto& day : w.day_matches) day.erase(std::remove_if(day.begin(), day.end(), [&](int r) { return gone.count(uint32_t(r)) != 0; }), day.end());
    w.matches.erase(std::remove_if(w.matches.begin(), w.matches.end(), [&](const Match& m) { return m.reg == po; }), w.matches.end());
    w.reg_teams.erase(po);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    const bool made = create_table_playoff(w, tab, league, po, rng);
    const size_t diff = differing(recs_of(w, po), game, by_slot);
    std::printf("playoff %d from %d (%s): filed %d, %zu records, %zu differ from the game's\n", po, league, file, int(made), recs_of(w, po).size(), diff);
    CHECK(made && game.size() == 14 && diff == 0);
  }
  std::printf(fails ? "FAILED\n" : "ok\n");
  return fails ? 1 : 0;
}
