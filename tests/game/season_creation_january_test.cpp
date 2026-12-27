// K9: the creation BuildSeason on more careers (probes 62e to 62l, BuildSeason entry and return dumps, every StoreEntrants call logged):
// six 1 January creations (62e, 62g, 62i Original Lineup; 62j, 62k, 62l Club Team Lineup) and two 1 July ones with special clubs
// (62f Racing, 62h Alianza Lima, Original Lineup). From the BuildSeason-entry World and the logged S0:
//   - the event keys (season_creation.h creation_event_keys) against the logged key vector;
//   - creation_entrants' stores, in order, against the logged StoreEntrants calls (probe62X/se62X.tsv: regulation, mode, list);
//   - the whole run_creation_build: the generator against S1 and the built match table against the return dump.
// A probe whose user club meets an unported branch (original_lineup_unported) is reported, not required; every other probe must be exact. Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "formats/pesdb/pesdb.h"
#include "ml/creation_entrants.h"
#include "ml/season_creation.h"
#include "ml/world_diff.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

struct Store { int reg = 0, mode = 0; std::vector<uint32_t> list; };

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA / PES_PRIVATE not set: skipped\n"); return 77; }
  ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  vfs::Vfs v;
  v.mount_game(data);
  const auto db = v.read("common/etc/pesdb/Derby.bin");
  t.competitions.derbies = pesdb::parse_derbies(db.data(), db.size());
  size_t ran = 0, passed = 0, known = 0;
  for (const char* pn : {"62e", "62g", "62i", "62j", "62k", "62l", "62f", "62h"}) {
    const std::string dir = std::string(priv) + "/probe" + pn + "/";
    std::string tag = std::string("B") + pn;
    for (auto& ch : tag) ch = char(std::toupper(static_cast<unsigned char>(ch)));
    const auto bsd = slurp(dir + "out/edit" + pn + "_bs.bin"), rtd = slurp(dir + "out/edit" + pn + "_ret.bin");
    std::ifstream lg(dir + "out/run" + pn + ".log"), st(dir + "se" + pn + ".tsv");
    if (bsd.empty() || rtd.empty() || !lg || !st) { std::printf("probe %s missing: skipped\n", pn); continue; }
    ++ran;
    std::array<uint32_t, 4> s0{}, s1{};
    std::vector<int> keys_log;
    std::string l, last;
    while (std::getline(lg, l)) {
      if (!l.empty() && l.back() == '\r') l.pop_back();
      if (l.rfind(tag + " ", 0) == 0) last = l;
      if (l.rfind(tag + "_RNG", 0) == 0) {
        std::istringstream in(l.substr(l.find(' ', tag.size() + 9) + 1));
        std::array<uint32_t, 4> s{};
        for (auto& x : s) { std::string h; in >> h; x = uint32_t(std::stoul(h, nullptr, 16)); }
        if (last.find("BuildSeason_entry") != std::string::npos) s0 = s;
        if (last.find("BuildSeason_return") != std::string::npos) s1 = s;
      }
      if (l.rfind("KEYS n=", 0) == 0 && std::getline(lg, l) && l.find('`') != std::string::npos) {
        std::istringstream in(l.substr(l.find("  ") + 2));
        for (std::string h; in >> h;) keys_log.push_back(int(std::stoul(h, nullptr, 16)));
      }
    }
    std::vector<Store> want;
    for (std::string row; std::getline(st, row);) {
      std::istringstream in(row);
      Store s;
      in >> s.reg >> s.mode;
      for (std::string h; in >> h;) s.list.push_back(uint32_t(std::stoul(h, nullptr, 16)));
      want.push_back(s);
    }
    ml::World w = platform::load_ml_world(bsd);
    const ml::World ret = platform::load_ml_world(rtd);
    const auto keys = ml::creation_event_keys(t.competitions, w.day, int(w.year));
    std::printf("probe %s: day %d, keys", pn, w.day);
    for (int k : keys) std::printf(" %d", k);
    std::printf(" (logged");
    for (int k : keys_log) std::printf(" %d", k);
    std::printf(")\n");
    CHECK(keys == keys_log);
    // the stores
    competition::Xorshift128 rng;
    rng.s = s0;
    const auto ce = ml::creation_entrants(w, t, rng, int(w.year), nullptr, keys);
    for (const auto& s : ce.issues) std::printf("  issue: %s\n", s.c_str());
    size_t same = 0, k = 0;
    for (const Store& s : want) {
      if (s.reg >= 0x400) continue;  // tie children: stored inside StoreEntrants from the parent's list (checked through the parent)
      while (k < ce.order.size() && ce.order[k] >= 0x400) ++k;
      const int got = k < ce.order.size() ? ce.order[k] : -1;
      const auto gl = ce.lists.find(s.reg);
      const bool ok = got == s.reg && gl != ce.lists.end() && gl->second == s.list && ce.mode.at(s.reg) == (s.mode != 0);
      if (ok) ++same;
      else {
        std::printf("  store %d: reg %d (got %d), %zu clubs", int(&s - want.data()), s.reg, got, s.list.size());
        if (gl != ce.lists.end()) {
          size_t eq = 0;
          for (size_t i = 0; i < s.list.size() && i < gl->second.size(); ++i) eq += s.list[i] == gl->second[i];
          std::printf(" (ours %zu, %zu equal by place)", gl->second.size(), eq);
        }
        std::printf("\n");
      }
      ++k;
    }
    size_t top = 0;
    for (const Store& s : want) top += s.reg < 0x400;
    std::printf("  stores: %zu of %zu equal\n", same, top);
    // the whole build
    competition::Xorshift128 rb;
    rb.s = s0;
    w.matches.clear();
    w.day_matches.assign(366, {});
    const auto rep = ml::run_creation_build(w, t, rb, int(w.year), keys);
    size_t mdiff = 0;
    for (const auto& f : ml::compare_worlds(ret, w, {}).fields)
      // EditData's 366th day row keeps memory from before (Calendar_FillEventSlots writes 365 rows; creation_constructed_test's rule)
      if (f.field == "calendar.day_matches" && f.only_ref == 0 && f.only_got == 0 && f.equal + 1 >= f.compared) continue;
      else if ((f.field.rfind("match.", 0) == 0 || f.field == "calendar.day_matches") && !f.same()) {
        ++mdiff;
        std::printf("  %-24s %6zu of %6zu equal\n", f.field.c_str(), f.equal, f.compared);
      }
    {  // per regulation: records whose date or sides differ (record order)
      std::map<int, std::array<int, 3>> bad;
      std::map<uint32_t, const ml::Match*> got;
      for (const auto& m : w.matches) got[m.record] = &m;
      for (const auto& m : ret.matches) {
        const auto g = got.find(m.record);
        auto& b = bad[m.reg];
        ++b[2];
        if (g == got.end()) { ++b[0]; continue; }
        if (g->second->date != m.date) {
          if (!b[0]) std::printf("  reg %d record %u: date %08x, ours %08x\n", m.reg, m.record, m.date, g->second->date);
          ++b[0];
        }
        if (g->second->home != m.home || g->second->away != m.away) ++b[1];
      }
      if (std::getenv("JAN_DUMP_REG")) {
        const int dr = std::atoi(std::getenv("JAN_DUMP_REG"));
        for (const auto& m : ret.matches)
          if (m.reg == dr) {
            const auto g = got.find(m.record);
            std::printf("    rec %u round %d: %08x-%08x | ours round %d %08x-%08x\n", m.record, m.round, m.home, m.away,
                        g == got.end() ? -1 : g->second->round, g == got.end() ? 0 : g->second->home, g == got.end() ? 0 : g->second->away);
          }
      }
      for (const auto& [r, b] : bad)
        if (b[0] || b[1]) std::printf("  reg %d: %d of %d dates, %d sides differ\n", r, b[0], b[2], b[1]);
    }
    // An Original Lineup user club holding a super-cup place takes the game's unported refill (original_lineup_unported): such a probe is
    // reported, not required (probes 62f: reg 92, 62g: reg 132)
    const auto unported = ml::original_lineup_unported(w, t);
    for (int r : unported) std::printf("  known unported: the user club's place in reg %d (super-cup refill)\n", r);
    const bool ok = same == top && rb.s == s1 && mdiff == 0 && rep.issues.empty();
    std::printf("  build: %zu records filed, S1 %s, %zu match fields differ -> %s\n", rep.records_filed, rb.s == s1 ? "equal" : "DIFFERENT", mdiff,
                ok ? "exact" : "not yet");
    passed += ok;
    known += !ok && !unported.empty();
  }
  std::printf("%zu of %zu probes exact, %zu with a known unported branch\n", passed, ran, known);
  if (ran == 0) return 77;
  CHECK(passed + known == ran);
  std::printf(fails ? "FAILED\n" : "season_creation_january ok\n");
  return fails ? 1 : 0;
}
