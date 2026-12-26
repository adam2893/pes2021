// K6b: the creation BuildSeason's stored entrant lists (ml/creation_entrants.h) against probes 58 and 59 (Arsenal, 1 July 2020) and 60 (an
// Argentine club, K6d), replayed
// from each run's generator state at BuildSeason entry (S0). Probe 58: the lists at BuildSeason return (FillEntrantLists has copied the stored
// lists). Probe 59: the StoreEntrants log (every stored list as written). Both: the generator state after the entrant phase equals the logged
// state of the first fixture draw (PickMatchSlot 0x14154EC4B), so every entrant draw is accounted for. Then rule checks on edited entry data.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "ml/creation_entrants.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}
uint32_t u32(const std::vector<uint8_t>& e, size_t o) { return e[o] | e[o + 1] << 8 | e[o + 2] << 16 | uint32_t(e[o + 3]) << 24; }

struct Log {
  std::array<uint32_t, 4> s0{}, first_fixture{};
  std::vector<std::pair<int, std::vector<uint32_t>>> stores;  // SE lines in order
  std::vector<uint32_t> bounds;                               // Below bounds before the first fixture draw (Next logged as 0)
};
Log read_log(const std::string& p) {
  Log L;
  std::ifstream f(p);
  std::vector<std::string> lines;
  for (std::string l; std::getline(f, l);) lines.push_back(l);
  bool fixture = false;
  for (size_t i = 0; i < lines.size(); ++i) {
    const std::string& l = lines[i];
    std::istringstream in(l);
    std::string tag;
    in >> tag;
    if (tag == "S0") for (auto& v : L.s0) { std::string x; in >> x; v = uint32_t(std::stoul(x, nullptr, 16)); }
    if (!fixture && (tag == "B" || tag == "N") && l.find("14154ec4b") == std::string::npos) {
      std::string tid, bound;
      in >> tid;
      if (tag == "B") { in >> bound; L.bounds.push_back(uint32_t(std::stoul(bound))); } else L.bounds.push_back(0);
      in.clear(); in.str(l); in >> tag;
    }
    if (tag == "B" && !fixture && l.find("14154ec4b") != std::string::npos) {
      std::string tid, bound, site;
      in >> tid >> bound >> site;
      for (auto& v : L.first_fixture) { std::string x; in >> x; v = uint32_t(std::stoul(x, nullptr, 16)); }
      fixture = true;
    }
    if (tag == "SE") {
      std::string reg, mode, caller, n;
      in >> reg >> mode >> caller >> n;
      const size_t cnt = std::stoul(n.substr(2));
      std::vector<uint32_t> v;
      for (size_t j = i + 1; v.size() < cnt && j < lines.size(); ++j) {
        std::istringstream d(lines[j]);
        std::string addr, x;
        d >> addr;
        while (v.size() < cnt && d >> x) v.push_back(uint32_t(std::stoul(x, nullptr, 16)));
      }
      L.stores.push_back({std::stoi(reg), v});
    }
  }
  return L;
}

// Live team list of every regulation in an EditData dump (row +0x170, count +0x30A & 0x7F).
std::map<int, std::vector<uint32_t>> dump_lists(const std::vector<uint8_t>& e) {
  std::map<int, std::vector<uint32_t>> m;
  for (uint32_t i = 0, n = u32(e, 0xD0BCF4); i < n; ++i) {
    const size_t o = 0xC12E9C + size_t(i) * 0x314;
    const int id = int16_t(e[o] | e[o + 1] << 8);
    for (size_t k = 0, c = std::min<size_t>(e[o + 0x30A] & 0x7F, 48); k < c; ++k) m[id].push_back(u32(e, o + 0x170 + 4 * k));
  }
  return m;
}
}  // namespace

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  auto t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  t.competitions.derbies = platform::read_derbies(data);

  for (int probe : {58, 59, 60}) {  // 60: another user club (K6d)
    const std::string dir = std::string(priv) + "/probe" + std::to_string(probe) + "/";
    const auto bs = slurp(dir + "edit" + std::to_string(probe) + "_bs.bin");
    const auto ret = slurp(dir + "edit" + std::to_string(probe) + "_ret.bin");
    const Log L = read_log(dir + "run" + std::to_string(probe) + ".log");
    if (bs.empty() || ret.empty()) { std::printf("probe %d missing: skipped\n", probe); if (probe == 60) continue; return 77; }
    const ml::World w = platform::load_ml_world(bs);
    competition::Xorshift128 rng;
    rng.s = L.s0;
    std::vector<uint32_t> bounds;
    rng.trace = &bounds;
    const auto got = ml::creation_entrants(w, t, rng, 2020);
    CHECK(rng.s == L.first_fixture);
    if (rng.s != L.first_fixture) {
      // the first draw whose bound differs from the log's (draws before the first fixture draw)
      size_t i = 0;
      for (; i < bounds.size() && i < L.bounds.size() && bounds[i] == L.bounds[i]; ++i) {}
      std::printf("  draws: built %zu, logged %zu, first difference at %zu (built %u, logged %u)\n", bounds.size(), L.bounds.size(), i,
                  i < bounds.size() ? bounds[i] : 0u, i < L.bounds.size() ? L.bounds[i] : 0u);
    }
    if (const ml::Team* u = w.user_team()) std::printf("probe %d user club: id %u, country %d\n", probe, u->handle >> 14, int(u->country));
    std::printf("probe %d: %zu lists, generator at the first fixture draw: %s\n", probe, got.lists.size(), rng.s == L.first_fixture ? "equal" : "DIFFERENT");
    size_t equal = 0, total = 0;
    auto cmp = [&](int reg, const std::vector<uint32_t>& want) {
      ++total;
      const auto it = got.lists.find(reg);
      const bool ok = it != got.lists.end() && it->second == want;
      equal += ok;
      if (!ok) std::printf("  reg %d differs (%zu built, %zu reference)\n", reg, it == got.lists.end() ? 0 : it->second.size(), want.size());
    };
    if (probe != 58) {
      // every StoreEntrants call, in order (the step's own order: leagues, cups, super cups, 7, 3, 2 and its ties, 5, 105, 107, then CONMEBOL)
      std::vector<int> order;
      for (const auto& [reg, l] : L.stores) { cmp(reg, l); order.push_back(reg); }
      CHECK(order == got.order);
      std::printf("  store order %s (%zu stores)\n", order == got.order ? "equal" : "DIFFERENT", order.size());
    } else {
      const auto bl = dump_lists(bs), rl = dump_lists(ret);
      for (int reg : got.order) cmp(reg, rl.count(reg) ? rl.at(reg) : std::vector<uint32_t>{});
      // and nothing else this phase stores: every list the return changed besides reg 1 (filed later in BuildSeason) is one of ours
      for (const auto& [reg, l] : rl)
        if (reg != 1 && (!bl.count(reg) || bl.at(reg) != l) && !got.lists.count(reg)) { std::printf("  reg %d changed but not built\n", reg); ++total; }
    }
    std::printf("  lists equal %zu of %zu\n", equal, total);
    CHECK(equal == total && total == 60);
  }

  // Rules on edited entry data (probe 58's World): the families must follow the entry table, not the vanilla lists.
  {
    const ml::World base = platform::load_ml_world(slurp(std::string(priv) + "/probe58/edit58_bs.bin"));
    auto run = [&](const ml::World& w) { competition::Xorshift128 r; r.s = {1, 2, 3, 4}; return ml::creation_entrants(w, t, r, 2020).lists; };
    const auto vanilla = run(base);
    // Reg 7 follows entry key 25's order; the CL holder joins reg 3 when absent.
    ml::World a = base;
    std::reverse(a.entry_keys[25].begin(), a.entry_keys[25].end());
    const auto la = run(a);
    CHECK(la.at(7).size() == 2 && la.at(7)[0] == vanilla.at(7)[1] && la.at(7)[1] == vanilla.at(7)[0]);
    // A super cup in +0x300 mode 2 is reversed: flip reg 86's mode.
    ml::World b = base;
    b.reg_words[86].w300 = (b.reg_words[86].w300 & 0x1FFFFFFFu) | 0x40000000u;
    const auto lb = run(b);
    CHECK(lb.at(86).size() == 2 && lb.at(86)[0] == vanilla.at(86)[1] && lb.at(86)[1] == vanilla.at(86)[0]);
    // Tiers: a club removed from keys 23 and 24 drops behind its league's key-23 clubs in the CL groups (reg 3 keeps its size).
    ml::World c = base;
    const uint32_t first = vanilla.at(3)[0];
    for (int k : {23, 24}) { auto& v = c.entry_keys[k]; v.erase(std::remove(v.begin(), v.end(), first >> 14), v.end()); }
    const auto lc = run(c);
    CHECK(lc.at(3).size() == 24);
    CHECK(lc.at(3).empty() || lc.at(3)[0] != first);
    // National cups take the league and the division below: empty the division below England's league and the cup shrinks to the league.
    ml::World d = base;
    const int below = d.reg_words.at(17).below;
    d.reg_teams[below].clear();
    const auto ld = run(d);
    CHECK(below > 0 && ld.at(23).size() == d.reg_teams.at(17).size());
  }

  {  // FUN_1413624C0 (ml::fill_short_list) against the emulated function on probe 40's dump (src/tools/oracle/spec_short_list_fill.py
     // writes s1b/c16/fill_expect40.tsv: mode, n, prefill, the game's result)
    const auto dump = slurp(std::string(priv) + "/probe40/edit40_1.bin");
    std::ifstream f(std::string(priv) + "/s1b/c16/fill_expect40.tsv");
    if (dump.empty() || !f) std::printf("fill_short_list: probe 40 or its expectation missing: skipped\n");
    else {
      const ml::World w = platform::load_ml_world(dump);
      auto hex_list = [](const std::string& s) {
        std::vector<uint32_t> v;
        std::stringstream ss(s);
        for (std::string x; std::getline(ss, x, ',');) if (!x.empty()) v.push_back(uint32_t(std::stoul(x, nullptr, 16)));
        return v;
      };
      int cases = 0;
      for (std::string l; std::getline(f, l);) {
        if (l.empty() || l[0] == '#') continue;
        std::stringstream ss(l);
        std::string mode, n, pre, res;
        std::getline(ss, mode, '\t'); std::getline(ss, n, '\t'); std::getline(ss, pre, '\t'); std::getline(ss, res, '\t');
        auto out = hex_list(pre);
        ml::fill_short_list(w, t.competitions, out, size_t(std::stoul(n)), std::stoi(mode));
        CHECK(out == hex_list(res));
        if (out != hex_list(res)) std::printf("fill_short_list mode %s n %s: %zu clubs, game %zu\n", mode.c_str(), n.c_str(), out.size(), hex_list(res).size());
        ++cases;
      }
      CHECK(cases == 4);
    }
  }

  std::printf(fails ? "FAILED\n" : "creation_entrants ok\n");
  return fails ? 1 : 0;
}
