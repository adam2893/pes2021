// Replays tests/behaviour/competition/shuffle_2026-11-04.txt against order_user_league.
// The relation data was not captured, so the test searches which related club(s) reproduce OUT.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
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

int main() {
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
  if (const char* d = std::getenv("PES_DATA"); d && *d) {
    replay_real(d, "shuffle_2026-11-04.txt", 0x194000);
    replay_real(d, "shuffle_manutd_2026-11-04.txt", 0x19000C);
  } else {
    std::printf("PES_DATA unset: real-data replays skipped\n");
  }
  std::printf(fails ? "FAILED\n" : "league_order ok\n");
  return fails ? 1 : 0;
}
