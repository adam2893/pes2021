// Replays tests/behaviour/competition/shuffle_2026-11-04.txt against order_user_league.
// The relation data was not captured, so the test searches which related club(s) reproduce OUT.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "competition/derby.h"
#include "competition/league_order.h"
#include "formats/pesdb/pesdb.h"
#include "pe_read.h"
#include "vfs/vfs.h"

using namespace pes::competition;
using Vec = std::vector<uint32_t>;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

// Second case: Man United, captured relation data, nothing fitted. User is IN[12], not the first club.
static void replay_manutd() {
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/shuffle_manutd_2026-11-04.txt");
  CHECK(f.good());
  Vec in, out, rl, rel_ok;
  std::array<uint32_t, 4> s0{}, s1{};
  std::vector<std::pair<uint32_t, bool>> elig;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    auto hex4 = [&](std::array<uint32_t, 4>& a) { for (auto& v : a) { std::string h; is >> h; v = std::stoul(h, nullptr, 16); } };
    auto hexv = [&](Vec& v) { std::string h; while (is >> h) v.push_back(std::stoul(h, nullptr, 16)); };
    auto field = [&](const std::string& k) {  // value of "k=hex" on this line
      auto p = line.find(k + "="); return std::stoul(line.substr(p + k.size() + 1), nullptr, 16);
    };
    if (tag == "IN") hexv(in);
    else if (tag == "OUT") hexv(out);
    else if (tag == "RL") hexv(rl);
    else if (tag == "S0") hex4(s0);
    else if (tag == "S1") hex4(s1);
    else if (tag == "REL" && field("ok") == 1) rel_ok.push_back(field("team") );
    else if (tag == "ELIG") elig.push_back({(uint32_t)field("team"), field("ok") == 1});
  }
  CHECK(in.size() == 20 && out.size() == 20 && rl.size() == 2 && rel_ok.size() == 2 && elig.size() == 2);
  if (in.size() != 20) return;
  const uint32_t user = 0x0019000C;
  CHECK(in[12] == user);
  auto in_list = [&](const Vec& v, uint32_t t) { return std::find(v.begin(), v.end(), t) != v.end(); };
  LeagueOrderQueries q;
  q.is_cpu = [&](uint32_t t) { return t != user; };
  q.related = [&](uint32_t, uint32_t t) { return in_list(rel_ok, t); };
  q.sort_related = [&](Vec& v) { v = rl; };
  q.rival_eligible = [&](uint32_t, uint32_t t) {
    for (auto& e : elig) if (e.first == t) return e.second;
    return false;
  };
  Vec t = in;
  Xorshift128 rng{s0};
  order_user_league(t, q, rng);
  CHECK(t == out);
  CHECK(rng.s == s1);
  CHECK(q.rival_eligible(user, 0x0019C00A) && !q.rival_eligible(user, 0x002B400B));
  std::printf("manutd case: %s\n", t == out && rng.s == s1 ? "ok" : "mismatch");
}

// Both captures again with the game's own data: Derby.bin through the VFS, the 0x50-pair rival table from the exe.
// Related-list sort is unknown (runtime table); identity order is enough because one element is left after the
// rival is removed in both captures.
static void replay_real(const char* data, const char* name, uint32_t user) {
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const auto b = vfs.read("common/etc/pesdb/Derby.bin");
  const auto derbies = pes::pesdb::parse_derbies(b.data(), b.size());
  const std::string pt = pe_read(std::string(data) + "/../PES2021.exe", 0x142991AE0, 0x50 * 8);
  CHECK(derbies.size() == 254 && pt.size() == 0x50 * 8);
  if (derbies.size() != 254 || pt.size() != 0x50 * 8) return;
  std::vector<RivalPair> pairs;
  for (size_t i = 0; i < 0x50; ++i) pairs.push_back({int32_t(pe_u32(pt, i * 8)), int32_t(pe_u32(pt, i * 8 + 4))});

  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/" + name);
  CHECK(f.good());
  Vec in, out;
  std::array<uint32_t, 4> s0{}, s1{};
  bool have_s1 = false;
  std::vector<std::string> rels;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    auto hex4 = [&](std::array<uint32_t, 4>& a) { for (auto& v : a) { std::string h; is >> h; v = std::stoul(h, nullptr, 16); } };
    auto hexv = [&](Vec& v) { std::string h; while (is >> h) v.push_back(std::stoul(h, nullptr, 16)); };
    if (tag == "IN") hexv(in);
    else if (tag == "OUT") hexv(out);
    else if (tag == "S0") hex4(s0);
    else if (tag == "S1") { hex4(s1); have_s1 = true; }
    else if (tag == "REL") rels.push_back(line);
  }
  CHECK(in.size() == 20 && out.size() == 20);
  LeagueOrderQueries q;
  q.is_cpu = [&](uint32_t t) { return t != user; };
  q.related = [&](uint32_t u, uint32_t t) { return is_related(derbies, u, t); };
  q.sort_related = [](Vec&) {};  // unported comparator, see above
  q.rival_eligible = [&](uint32_t u, uint32_t t) { return rival_eligible(pairs, u, t); };
  Vec t = in;
  Xorshift128 rng{s0};
  order_user_league(t, q, rng);
  CHECK(t == out);
  if (have_s1) CHECK(rng.s == s1);
  for (const auto& l : rels) {  // REL lines (Man United only): lookup agrees on ok, x, kind
    auto fld = [&](const std::string& k) { auto p = l.find(k + "="); return std::stoul(l.substr(p + k.size() + 1), nullptr, 16); };
    const auto r = get_relation(derbies, user, uint32_t(fld("team")));
    CHECK(r.has_value() == (fld("ok") == 1));
    if (r) CHECK(r->x == fld("x") && r->kind == fld("kind"));
  }
  std::printf("real-data %s: %s\n", name, t == out ? "ok" : "mismatch");
}

// Probe 18: every Random_ShuffleTeams call of one season build (89 calls from five sites) replays from its entry state.
static void replay_shuffles() {
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/shuffles_psg_2026-11-05.txt");
  CHECK(f.good());
  Vec in, out;
  std::array<uint32_t, 4> s0{}, s1{};
  int calls = 0, ok = 0;
  auto check = [&] {
    if (in.empty()) return;
    Vec t = in;
    Xorshift128 rng{s0};
    shuffle_teams(t, rng);
    ++calls;
    ok += t == out && rng.s == s1;
    in.clear();
    out.clear();
  };
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag, h;
    is >> tag;
    if (tag == "SH") check();
    else if (tag == "IN") while (is >> h) in.push_back(std::stoul(h, nullptr, 16));
    else if (tag == "OUT") while (is >> h) out.push_back(std::stoul(h, nullptr, 16));
    else if (tag == "S0" || tag == "S1") for (auto& v : tag == "S0" ? s0 : s1) { is >> h; v = std::stoul(h, nullptr, 16); }
  }
  check();
  std::printf("shuffles: %d of %d replayed\n", ok, calls);
  CHECK(calls == 89 && ok == calls);
}

// Hand case: 6 teams, pots {1,2,3,4} and {5,6}. Shuffle of a pot of k draws below(k) each step (swap-remove);
// the rng here is scripted by choosing a state, so compare against the same shuffle run by hand through shuffle_teams.
static void unit_draw_pots() {
  const int32_t table[6] = {3, 1, 6, 2, 5, 4};
  Vec t = {1, 2, 3, 4, 5, 6};
  Xorshift128 a{{1, 2, 3, 4}}, b = a;
  Vec p1 = {1, 2, 3, 4}, p2 = {5, 6};
  shuffle_teams(p1, b);
  shuffle_teams(p2, b);
  Vec cat = p1;
  cat.insert(cat.end(), p2.begin(), p2.end());
  Vec want;
  for (int32_t v : table) want.push_back(cat[v - 1]);
  CHECK(draw_pots(t, table, a));
  CHECK(t == want && a.s == b.s);
  CHECK(t != Vec({1, 2, 3, 4, 5, 6}));
  Vec u = {1, 2, 3};
  CHECK(!draw_pots(u, table, a) && u == Vec({1, 2, 3}));  // table size mismatch: untouched
  const int32_t bad[3] = {1, 2, 4};
  CHECK(!draw_pots(u, bad, a));
  std::printf("draw_pots unit: %s\n", fails ? "FAIL" : "ok");
}

// Slot table for n entrants, read from the exe; empty on failure.
static std::vector<int32_t> read_slot_table(const char* data, unsigned n) {
  static const uint64_t addr[] = {0x142988338, 0x142988348, 0x142988360, 0x142988380, 0x1429883a8, 0x1429883d8, 0x142988410,
                           0x142988450, 0x1429884a0, 0x1429884f0, 0x142988550, 0x1429885d0, 0x142988670, 0x142988710,
                           0x1429887c0, 0x142988870, 0x142988920, 0x1429889d0, 0x142988a90, 0x142988b50, 0x142988c10};
  static const unsigned tn[] = {4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 32, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48};
  size_t ti = 0;
  while (ti < std::size(tn) && tn[ti] != n) ++ti;
  if (ti == std::size(tn)) return {};
  const std::string raw = pe_read(std::string(data) + "/../PES2021.exe", addr[ti], n * 4);
  if (raw.size() != n * 4) return {};
  std::vector<int32_t> table;
  for (unsigned i = 0; i < n; ++i) table.push_back(int32_t(pe_u32(raw, i * 4)));
  return table;
}

// Sort with ties. keys {5,7,5,9,7} on handles A..E (1..5):
// i=0: j1 5<7 swap -> B A C D E keys 7 5 5 9 7; j2 7<5 no; j3 7<9 swap -> D A C B E keys 9 5 5 7 7; j4 no.
// i=1: j2 5<5 no; j3 5<7 swap -> D B C A E keys 9 7 5 5 7; j4 7<7 no.
// i=2: j3 5<5 no; j4 5<7 swap -> D B E A C keys 9 7 7 5 5. i=3: j4 5<5 no. Result D B E A C = 4 2 5 1 3.
// Probe 29 (2026-11-06): the state before the reg 105/107 pool step's first shuffle and the state after the deal's
// std::shuffle (next logged state). The user's club was in the 11-club pool: 10 + 8 Below draws, then 7 Next steps.
static void unit_reg69_pool() {
  using namespace pes::competition;
  const std::vector<uint32_t> pool = {101u << 14, 100u << 14, 179u << 14, 124u << 14, 119u << 14, 120u << 14,
                                      121u << 14, 191u << 14, 172u << 14, 109u << 14, 127u << 14};
  const std::array<uint32_t, 4> s0 = {0xb5537aad, 0xf57d2555, 0x52bf288b, 0xfbb1b81c};
  const std::array<uint32_t, 4> s1 = {0x1f7ad5a7, 0x3e3179a9, 0xe35d0cee, 0x231265cc};
  Xorshift128 rng{s0};
  auto out = draw_reg69_pool(pool, (124u << 14) | 7, 8, rng);
  CHECK(out.size() == 8 && std::count(out.begin(), out.end(), (124u << 14) | 7) == 1);
  shuffle_msvc(out, rng);
  CHECK(rng.s == s1);
  Xorshift128 other{s0};  // user outside the pool (as in probe 19): one draw more, so the state differs
  auto o2 = draw_reg69_pool(pool, 108u << 14, 8, other);
  shuffle_msvc(o2, other);
  CHECK(other.s != s1);
}

// Probe 28: the whole reg 105/107 step from game files (Team.bin countries as the association key).
static void replay_pool69(const char* data) {
  using namespace pes::competition;
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  const auto tb = vfs.read("common/etc/pesdb/Team.bin");
  std::map<uint32_t, int32_t> country;
  for (const auto& t : pes::pesdb::parse_teams(tb.data(), tb.size())) country[t.id] = int32_t(t.country);
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/pool69_run28_2026-11-06.txt");
  CHECK(f.good());
  std::map<std::string, std::vector<uint32_t>> v;
  std::string line;
  while (std::getline(f, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream is(line);
    std::string tag, h;
    is >> tag;
    if (tag == "REG") { is >> h; tag += h; }
    while (is >> h) v[tag].push_back(uint32_t(std::stoul(h, nullptr, 16)));
  }
  Xorshift128 rng;
  for (size_t i = 0; i < 4; ++i) rng.s[i] = v["S0"][i];
  std::vector<uint32_t> pool;  // the caller resolves each pool club to its live handle
  for (uint32_t p : v["POOL"]) {
    uint32_t h = p;
    for (uint32_t l : v["LIVE"]) if (l >> 14 == p >> 14) h = l;
    pool.push_back(h);
  }
  const auto out = draw_reg69_pool(pool, v["USER"][0], 8, rng);
  CHECK(out == v["DEALIN"]);
  const auto dealt = deal_by_association(out, 2, [&](uint32_t h) { return country.at(h >> 14); }, rng);
  CHECK(dealt == v["DEALOUT"]);
  CHECK(std::vector<uint32_t>(rng.s.begin(), rng.s.end()) == v["S1"]);
  std::vector<uint32_t> r105, r107;
  store_reg69_groups(dealt, r105, r107);
  CHECK(r105 == v["REG105"] && r107 == v["REG107"]);
}

static void unit_sort() {
  const uint8_t k[] = {0, 5, 7, 5, 9, 7};
  Vec t = {1, 2, 3, 4, 5};
  sort_by_key_desc(t, [&](uint32_t h) { return k[h]; });
  CHECK(t == Vec({4, 2, 5, 1, 3}));
  std::printf("sort_by_key_desc unit: %s\n", fails ? "FAIL" : "ok");
}

// Probes 19/20: 14 whole cup draws, unsorted IN -> sort_by_key_desc -> draw_pots == OUT.
static void replay_cup_draws(const char* data) {
  std::map<uint32_t, uint8_t> keys;
  {
    std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/team_keys_2026-11-05.txt");
    CHECK(f.good());
    std::string tag, h, v;
    while (f >> tag) {
      if (tag == "KEY") { f >> h >> v; keys[std::stoul(h, nullptr, 16)] = uint8_t(std::stoul(v)); }
      else f.ignore(1 << 16, '\n');
    }
  }
  struct Draw { unsigned n = 0; Vec in, out; std::array<uint32_t, 4> s0{}; };
  std::vector<Draw> draws;
  {
    std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/drawpots_run19_2026-11-05.txt");
    CHECK(f.good());
    std::string line, h;
    while (std::getline(f, line)) {
      std::istringstream is(line);
      std::string tag;
      is >> tag;
      if (tag == "DRAW") { draws.emplace_back(); std::string r; is >> r >> draws.back().n; }
      else if (draws.empty()) continue;
      else if (tag == "IN") while (is >> h) draws.back().in.push_back(std::stoul(h, nullptr, 16));
      else if (tag == "OUT") while (is >> h) draws.back().out.push_back(std::stoul(h, nullptr, 16));
      else if (tag == "S0") for (auto& v : draws.back().s0) { is >> h; v = std::stoul(h, nullptr, 16); }
    }
  }
  CHECK(draws.size() == 14);
  int ok = 0;
  for (auto& d : draws) {
    Vec teams = d.in;
    bool all_keys = true;
    for (uint32_t t : teams) all_keys = all_keys && keys.count(t);
    CHECK(all_keys);
    sort_by_key_desc(teams, [&](uint32_t t) { return keys.count(t) ? keys[t] : uint8_t(0); });
    const auto table = read_slot_table(data, d.n);
    Xorshift128 rng{d.s0};
    const bool good = all_keys && teams.size() == d.n && draw_pots(teams, table, rng) && teams == d.out;
    CHECK(good);
    ok += good;
  }
  std::printf("cup draws end-to-end: %d of 14 ok\n", ok);
  CHECK(ok == 14);
}

// Probe 18: 14 pot-draw sequences (return site 14155deea) against the stored lists; tables from the exe.
static void replay_pot_draws(const char* data) {
  struct Call { Vec in; std::array<uint32_t, 4> s0{}, s1{}; };
  std::vector<Call> pots;
  {
    std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/shuffles_psg_2026-11-05.txt");
    CHECK(f.good());
    std::string line, h;
    bool keep = false;
    while (std::getline(f, line)) {
      std::istringstream is(line);
      std::string tag;
      is >> tag;
      if (tag == "SH") { std::string k, site; is >> k >> site; keep = site == "14155deea"; if (keep) pots.emplace_back(); }
      else if (!keep) continue;
      else if (tag == "IN") while (is >> h) pots.back().in.push_back(std::stoul(h, nullptr, 16));
      else if (tag == "S0" || tag == "S1") for (auto& v : tag == "S0" ? pots.back().s0 : pots.back().s1) { is >> h; v = std::stoul(h, nullptr, 16); }
    }
  }
  std::map<int, Vec> stored;
  {
    std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/stored_psg_2026-11-05.txt");
    CHECK(f.good());
    std::string line, h;
    int reg = -1;
    while (std::getline(f, line)) {
      std::istringstream is(line);
      std::string tag;
      is >> tag;
      if (tag == "STORED") { std::string r; is >> r; reg = std::stoi(r.substr(4)); if (stored.count(reg)) reg = -2; else stored[reg]; }
      else if (tag == "TEAMS" && reg >= 0) while (is >> h) stored[reg].push_back(std::stoul(h, nullptr, 16));
    }
  }
  const int regs[14] = {23, 24, 25, 26, 27, 28, 53, 122, 123, 124, 125, 137, 142, 59};
  const unsigned sizes[14] = {44, 40, 42, 40, 18, 18, 20, 16, 16, 10, 18, 12, 12, 24};
  const uint64_t addr[] = {0x142988338, 0x142988348, 0x142988360, 0x142988380, 0x1429883a8, 0x1429883d8, 0x142988410,
                           0x142988450, 0x1429884a0, 0x1429884f0, 0x142988550, 0x1429885d0, 0x142988670, 0x142988710,
                           0x1429887c0, 0x142988870, 0x142988920, 0x1429889d0, 0x142988a90, 0x142988b50, 0x142988c10};
  const unsigned tn[] = {4, 6, 8, 10, 12, 14, 16, 18, 20, 24, 32, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48};
  size_t at = 0;
  int ok = 0;
  for (int d = 0; d < 14; ++d) {
    const unsigned n = sizes[d];
    Vec sorted;
    const size_t first = at;
    while (at < pots.size() && sorted.size() < n) { sorted.insert(sorted.end(), pots[at].in.begin(), pots[at].in.end()); ++at; }
    CHECK(sorted.size() == n && at - first == (n + 3) / 4);
    size_t ti = 0;
    while (ti < std::size(tn) && tn[ti] != n) ++ti;
    CHECK(ti < std::size(tn));
    if (sorted.size() != n || ti == std::size(tn)) continue;
    const std::string raw = pe_read(std::string(data) + "/../PES2021.exe", addr[ti], n * 4);
    CHECK(raw.size() == n * 4);
    if (raw.size() != n * 4) continue;
    std::vector<int32_t> table;
    for (unsigned i = 0; i < n; ++i) table.push_back(int32_t(pe_u32(raw, i * 4)));
    Xorshift128 rng{pots[first].s0};
    const bool done = draw_pots(sorted, table, rng);
    const bool good = done && stored.count(regs[d]) && sorted == stored[regs[d]] && rng.s == pots[at - 1].s1;
    CHECK(good);
    ok += good;
  }
  CHECK(at == pots.size());
  std::printf("pot draws: %d of 14 ok\n", ok);
}

int main() {
  {  // fill_short_list: duplicates dropped, best value (lowest position) taken first, listed clubs skipped, stops at n
    Vec out = {7};
    const Vec cand = {5, 7, 9, 5, 3, 8};
    const std::map<uint32_t, uint32_t> pos = {{3, 4}, {5, 1}, {7, 2}, {9, 3}};  // 8: no ranking entry (0xFFFFFFFF, last)
    auto value = [&](uint32_t h) { const auto it = pos.find(h); return it == pos.end() ? 0xFFFFFFFFu : it->second; };
    CHECK(fill_short_list(out, 4, cand, value) && out == (Vec{7, 5, 9, 3}));
    Vec all;
    CHECK(!fill_short_list(all, 9, cand, value) && all == (Vec{5, 7, 9, 3, 8}));
  }
  {  // draw_reg69_pool's record walk: a listed record does not stop it; the next record with the same id is taken
    Xorshift128 rng;
    rng.s = {1, 2, 3, 4};
    const Vec records = {(1u << 14) | 1, (2u << 14) | 2, (2u << 14) | 3};
    const Vec out = draw_reg69_pool({(2u << 14) | 2, (2u << 14) | 2}, 0xFFFFFFFFu, 4, rng, {}, &records);
    CHECK(out.size() == 2 && std::count(out.begin(), out.end(), (2u << 14) | 2) == 1 && std::count(out.begin(), out.end(), (2u << 14) | 3) == 1);
  }
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/shuffle_2026-11-04.txt");
  CHECK(f.good());
  Vec in, out;
  std::vector<std::array<uint32_t, 4>> states;  // S0, then the state before each draw
  std::vector<uint32_t> ranges;
  std::array<uint32_t, 4> s0{}, s1{};
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    auto hex4 = [&](std::array<uint32_t, 4>& a) { for (auto& v : a) { std::string h; is >> h; v = std::stoul(h, nullptr, 16); } };
    auto hexv = [&](Vec& v) { std::string h; while (is >> h) v.push_back(std::stoul(h, nullptr, 16)); };
    if (tag == "IN") hexv(in);
    else if (tag == "OUT") hexv(out);
    else if (tag == "S0") hex4(s0);
    else if (tag == "S1") hex4(s1);
    else if (tag == "S") { std::array<uint32_t, 4> a; hex4(a); states.push_back(a); }
    else if (tag == "R") { std::string idx, n; is >> idx >> n; ranges.push_back(std::stoul(n.substr(2))); }
  }
  CHECK(in.size() == 20 && out.size() == 20 && ranges.size() == 19 && states.size() == 19);
  if (fails) return 1;

  // xorshift: each draw moves the state to the next S line (the last one to S1).
  for (size_t i = 0; i < states.size(); ++i) {
    Xorshift128 r{states[i]};
    r.below(ranges[i]);
    CHECK(r.s == (i + 1 < states.size() ? states[i + 1] : s1));
  }
  CHECK(states[0] == s0);

  // replay: user is the first club (OUT starts with it); search ordered related lists of 1 or 2 clubs.
  const uint32_t user = in[0];
  Vec others(in.begin() + 1, in.end());
  int matches = 0;
  auto attempt = [&](const Vec& rel, int eligible_idx) {
    LeagueOrderQueries q;
    q.is_cpu = [&](uint32_t t) { return t != user; };
    q.related = [&](uint32_t, uint32_t t) { return std::find(rel.begin(), rel.end(), t) != rel.end(); };
    q.sort_related = [&](Vec& v) { v = rel; };
    q.rival_eligible = [&](uint32_t, uint32_t t) { return eligible_idx >= 0 && t == rel[eligible_idx]; };
    Vec t = in;
    Xorshift128 rng{s0};
    order_user_league(t, q, rng);
    if (t == out) {
      ++matches;
      std::printf("match: related=");
      for (uint32_t h : rel) std::printf("%08x(team %u) ", h, h >> 14);
      std::printf("eligible=%d\n", eligible_idx);
    }
  };
  for (uint32_t a : others) {
    attempt({a}, -1);
    for (uint32_t b : others)
      if (a != b) { attempt({a, b}, -1); attempt({a, b}, 0); attempt({a, b}, 1); }
  }
  std::printf("matches=%d\n", matches);
  CHECK(matches > 0);
  replay_manutd();
  replay_shuffles();
  unit_draw_pots();
  unit_sort();
  unit_reg69_pool();
  if (const char* d = std::getenv("PES_DATA"); d && *d) {
    replay_real(d, "shuffle_2026-11-04.txt", 0x194000);
    replay_real(d, "shuffle_manutd_2026-11-04.txt", 0x19000C);
    replay_pot_draws(d);
    replay_cup_draws(d);
    replay_pool69(d);
    replay_real(d, "shuffle_psg_2026-11-05.txt", 0x1C804A);
  } else {
    std::printf("PES_DATA unset: real-data replays skipped\n");
  }
  std::printf(fails ? "FAILED\n" : "league_order ok\n");
  const char* d = std::getenv("PES_DATA");
  return fails ? 1 : (d && *d) ? 0 : 77;  // 77: the real-data replays did not run (reported as skipped)
}
