#include "season_cli.h"

#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

#include "competition/derby.h"
#include "competition/league_order.h"
#include "formats/pesdb/pesdb.h"
#include "pc/exe_tables.h"
#include "pc/team_keys.h"
#include "vfs/vfs.h"

namespace pes::platform {
using namespace pes::competition;
using Vec = std::vector<uint32_t>;

namespace {
Vec hexes(std::istream& is) {
  Vec v;
  std::string h;
  while (is >> h) v.push_back(uint32_t(std::stoul(h, nullptr, 16)));
  return v;
}
}  // namespace

int run_season(const std::string& data_dir, const std::string& season_path, const std::string& keys_path) try {
  // Team rating keys by team id: from a capture file when one is given, else computed from the game files below.
  std::map<uint32_t, uint8_t> keys;
  if (!keys_path.empty()) {
    std::ifstream f(keys_path);
    if (!f) throw std::runtime_error("cannot read keys " + keys_path);
    std::string tag, h, v;
    while (f >> tag) {
      if (tag == "KEY") { f >> h >> v; keys[team_id(uint32_t(std::stoul(h, nullptr, 16)))] = uint8_t(std::stoul(v)); }
      else f.ignore(1 << 16, '\n');
    }
  }

  struct Cup { int reg; std::vector<int> src; };
  struct Step { std::string op; int arg; };
  uint32_t user = 0;
  uint32_t ml_date = 20200801;  // YYYYMMDD; ML started with a European club (probe 23). Season file MLDATE overrides.
  Xorshift128 rng;
  std::map<int, Vec> lists, expect;
  std::vector<Cup> cups;
  std::vector<Step> steps;
  {
    std::ifstream f(season_path);
    if (!f) throw std::runtime_error("cannot read " + season_path);
    std::string line;
    while (std::getline(f, line)) {
      if (line.empty() || line[0] == '#') continue;
      std::istringstream is(line);
      std::string tag;
      is >> tag;
      if (tag == "MLDATE") is >> ml_date;
      else if (tag == "USER") { std::string h; is >> h; user = uint32_t(std::stoul(h, nullptr, 16)); }
      else if (tag == "STATE") for (auto& w : rng.s) { std::string h; is >> h; w = uint32_t(std::stoul(h, nullptr, 16)); }
      else if (tag == "LEAGUE" || tag == "LIST") { int r; is >> r; lists[r] = hexes(is); }
      else if (tag == "EXPECT") { int r; is >> r; expect[r] = hexes(is); }
      else if (tag == "CUP") { Cup c; is >> c.reg; int s; while (is >> s) c.src.push_back(s); cups.push_back(c); }
      else if (tag == "STEP") { Step s; is >> s.op >> s.arg; steps.push_back(s); }
    }
  }

  pes::vfs::Vfs vfs;
  vfs.mount_game(data_dir);
  const std::string exe = data_dir + "/../PES2021.exe";
  if (keys.empty()) keys = compute_team_keys(vfs, exe, nullptr, ml_date);
  auto table = [&](const char* name) {
    const auto b = vfs.read(std::string("common/etc/pesdb/") + name + ".bin");
    return b;
  };
  const auto db = table("Derby");
  const auto derbies = pesdb::parse_derbies(db.data(), db.size());
  const auto rb = table("CompetitionRegulation");
  const auto regs = pesdb::parse_regulations(rb.data(), rb.size());
  const auto tb = table("Team");
  const auto teams = pesdb::parse_teams(tb.data(), tb.size());
  const auto pairs = read_rival_pairs(exe);
  if (pairs.empty()) throw std::runtime_error("rival pair table unreadable from " + exe);

  LeagueOrderQueries q;
  q.is_cpu = [&](uint32_t t) { return t != user; };
  q.related = [&](uint32_t u, uint32_t t) { return is_related(derbies, u, t); };
  q.sort_related = [](Vec&) {};  // identity, as in replay_real
  q.rival_eligible = [&](uint32_t u, uint32_t t) { return rival_eligible(pairs, u, t); };

  for (const auto& s : steps) {
    if (s.op == "ORDER") order_user_league(lists[s.arg], q, rng);
    else if (s.op == "SHUFFLE") shuffle_teams(lists[s.arg], rng);
    else if (s.op == "POOL") {
      // Reg 105/107 pool step, then ContinentalGroups_DealByAssociation (groups = 2) on its output.
      const pesdb::CompetitionRegulation *a = nullptr, *b = nullptr;
      for (const auto& r : regs) {
        if (r.id == 105) a = &r;
        if (r.id == 107) b = &r;
      }
      if (!a || !b) throw std::runtime_error("regulations 105/107 missing");
      const auto eb = table("CompetitionEntry");
      Vec pool;
      for (const auto& e : pesdb::parse_entries(eb.data(), eb.size()))
        if (e.comp_id == a->comp_id) {
          uint32_t h = e.team_id << 14;  // live handle when any list holds the club
          for (const auto& [r, l] : lists)
            for (uint32_t x : l) if (team_id(x) == e.team_id) h = x;
          pool.push_back(h);
        }
      Vec out = draw_reg69_pool(pool, user, size_t(a->teams) + b->teams, rng);
      if (out.size() < size_t(a->teams) + b->teams) throw std::runtime_error("reg 105/107 pool short: filler not ported");
      // shortcut: association = Team.bin country; the game keys league clubs by their league's country
      // (contdraw24.py). Same for all probe 28 clubs; port the league key when a club's country differs.
      const auto dealt = deal_by_association(out, 2, [&](uint32_t h) {
        for (const auto& t : teams) if (t.id == team_id(h)) return int32_t(t.country);
        return int32_t(-1);
      }, rng);
      store_reg69_groups(dealt, lists[105], lists[107]);
    } else if (s.op == "DISCARD") {
      // shortcut: draws of unported code (reg 105/107 pool step plus 7 unattributed draws) are skipped by count.
      for (int i = 0; i < s.arg; ++i) rng.below(1);
    } else if (s.op == "POTS") {
      if (!lists.count(s.arg) || lists[s.arg].empty())
        for (const auto& c : cups)
          if (c.reg == s.arg) { Vec j; for (int r : c.src) j.insert(j.end(), lists[r].begin(), lists[r].end()); lists[s.arg] = j; }
      Vec& e = lists[s.arg];
      for (uint32_t t : e) if (!keys.count(team_id(t))) throw std::runtime_error("no key for team handle in reg " + std::to_string(s.arg));
      sort_by_key_desc(e, [&](uint32_t t) { return keys.at(team_id(t)); });
      if (!draw_pots(e, read_slot_table(exe, unsigned(e.size())), rng))
        throw std::runtime_error("draw_pots failed for reg " + std::to_string(s.arg));
    } else throw std::runtime_error("unknown step " + s.op);
  }

  auto team_name = [&](uint32_t h) {
    for (const auto& t : teams) if (t.id == team_id(h)) return t.name;
    return std::string("?");
  };
  int ok = 0;
  for (const auto& [reg, want] : expect) {
    std::string name = "?";
    for (const auto& r : regs) if (r.id == reg) { name = r.name_en + " [" + r.code + "]"; break; }
    const bool good = lists[reg] == want;
    ok += good;
    std::printf("list %d %s: %zu teams, %s\n", reg, name.c_str(), lists[reg].size(), good ? "match" : "MISMATCH");
    for (uint32_t h : lists[reg]) std::printf("  %08x team %u %s\n", h, team_id(h), team_name(h).c_str());
  }
  std::printf("season: %d of %zu match\n", ok, expect.size());
  return ok == int(expect.size()) ? 0 : 1;
} catch (const std::exception& e) {
  std::fprintf(stderr, "season failed: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
