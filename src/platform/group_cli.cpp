#include "group_cli.h"

#include <algorithm>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>

#include "competition/club_ranking.h"
#include "competition/derby.h"
#include "competition/group_draw.h"
#include "formats/pesdb/pesdb.h"
#include "pc/team_keys.h"
#include "vfs/vfs.h"

namespace pes::platform {
using namespace pes::competition;

namespace {
struct Draw {
  int reg = 0;
  std::vector<uint32_t> in, out;
  std::array<uint32_t, 4> state{};
  bool have_state = false;
};

std::vector<Draw> parse_capture(const std::string& path) {
  std::ifstream f(path);
  if (!f) throw std::runtime_error("cannot read " + path);
  std::vector<Draw> v;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    if (tag == "DRAW") { v.emplace_back(); is >> v.back().reg; }
    else if (v.empty()) continue;
    else if (tag == "IN" || tag == "OUT") {
      if (tag == "OUT") { int r; is >> r; }
      std::vector<uint32_t> h;
      std::string x;
      while (is >> x) h.push_back(uint32_t(std::stoul(x, nullptr, 16)));
      (tag == "IN" ? v.back().in : v.back().out) = h;
    } else if (tag == "X" && !v.back().have_state) {
      std::string bound, caller;
      is >> bound >> caller;
      if (caller.size() >= 8 && caller.compare(caller.size() - 8, 8, "41545682") == 0) {
        for (auto& w : v.back().state) { std::string h; is >> h; w = uint32_t(std::stoul(h, nullptr, 16)); }
        v.back().have_state = true;
      }
    }
  }
  return v;
}

template <class T, class P>
std::vector<T> table(const pes::vfs::Vfs& vfs, const char* name, P parse) {
  const auto b = vfs.read(std::string("common/etc/pesdb/") + name + ".bin");
  return parse(b.data(), b.size());
}

bool contains(const std::string& s, const char* w) { return s.find(w) != std::string::npos; }
}  // namespace

int run_groups(const std::string& data_dir, const std::string& capture_path, const std::string& records_path) try {
  const auto draws = parse_capture(capture_path);
  pes::vfs::Vfs vfs;
  vfs.mount_game(data_dir);
  const std::string exe = data_dir + "/../PES2021.exe";
  const auto teams = table<pesdb::Team>(vfs, "Team", pesdb::parse_teams);
  const auto comps = table<pesdb::Competition>(vfs, "Competition", pesdb::parse_competitions);
  const auto entries = table<pesdb::CompetitionEntry>(vfs, "CompetitionEntry", pesdb::parse_entries);
  const auto regs = table<pesdb::CompetitionRegulation>(vfs, "CompetitionRegulation", pesdb::parse_regulations);

  std::map<uint32_t, const pesdb::Team*> team_by_id;
  for (const auto& t : teams) team_by_id[t.id] = &t;
  std::map<int, const pesdb::Competition*> comp_by_id;
  for (const auto& c : comps) comp_by_id[c.id] = &c;

  // Association keys: league regulations (main rows) in file order; top[area] = first such regulation id.
  std::vector<const pesdb::CompetitionRegulation*> leagues;
  std::map<int, int> top;
  for (const auto& r : regs) {
    const auto c = comp_by_id.find(r.comp_id);
    if (r.parent != 0 || !contains(r.code, "_LEAGUE") || c == comp_by_id.end()) continue;
    const int area = c->second->area;
    if (area == 1 || area == 25 || area == 26 || contains(r.code, "CHAMPIONS") || contains(r.code, "EUROPE_LEAGUE")) continue;
    leagues.push_back(&r);
    top.emplace(area, r.id);
  }
  std::map<uint32_t, int> league_of_team;  // team id -> league key (first matching regulation in table order)
  for (const auto* r : leagues) {
    const int area = comp_by_id.at(r->comp_id)->area;
    for (const auto& e : entries)
      if (e.comp_id == r->comp_id) league_of_team.emplace(e.team_id, top.at(area));
  }

  // Club ranks. shortcut: team-record order from the probe 23 fixture; upgrade when the ML team map order is
  // rebuilt from files (the first 480 records are known to be 26 league lists in CompetitionEntry slot order; the rest is not rebuilt).
  const auto strengths = compute_club_strengths(vfs, exe);
  std::vector<ClubStrength> clubs;
  {
    std::ifstream f(records_path);
    if (!f) throw std::runtime_error("cannot read " + records_path);
    std::string tag;
    while (f >> tag) {
      if (tag != "RECORD") { f.ignore(1 << 16, '\n'); continue; }
      uint32_t id, idx, flags, b41c;
      f >> id >> idx >> flags >> b41c;
      if (flags != 0 || b41c == 123) continue;
      const auto it = strengths.find(id);
      clubs.push_back({(id << 14) | idx, it == strengths.end() ? 0 : it->second});
    }
  }
  const auto order = rank_clubs(clubs);
  std::map<uint32_t, uint32_t> rank_of;
  for (size_t i = 0; i < order.size(); ++i) rank_of[order[i]] = uint32_t(i + 1);

  // UEFA_SUPER_CUP holder: team in slot 1 of that competition.
  uint32_t holder_id = 0xFFFFFFFF;
  for (const auto& c : comps)
    if (c.code == "UEFA_SUPER_CUP")
      for (const auto& e : entries) if (e.comp_id == c.id && e.slot == 1) holder_id = e.team_id;

  auto name_of = [&](uint32_t h) {
    const auto t = team_by_id.find(team_id(h));
    return t == team_by_id.end() ? std::string("?") : t->second->name;
  };
  int ok = 0;
  for (const auto& d : draws) {
    const pesdb::CompetitionRegulation* reg = nullptr;
    for (const auto& r : regs) if (r.id == d.reg) { reg = &r; break; }
    if (!reg || !d.have_state) throw std::runtime_error("draw " + std::to_string(d.reg) + ": no regulation or RNG state");
    const unsigned groups = reg->teams / 4;
    std::vector<GroupDrawTeam> entrants;
    for (uint32_t h : d.in) {
      const auto t = team_by_id.find(team_id(h));
      if (t == team_by_id.end()) throw std::runtime_error("unknown team in draw input");
      const auto rk = rank_of.find(h);
      const auto lg = league_of_team.find(t->second->id);
      const int32_t country = int32_t(t->second->country);
      GroupDrawTeam e{h, rk == rank_of.end() ? 0xFFFFFFFFu : rk->second, country, -1, country};
      if (lg != league_of_team.end()) { e.country = -1; e.league = lg->second; }
      entrants.push_back(e);
    }
    std::vector<uint32_t> priority;
    if (d.reg == 3) {
      uint32_t holder = 0xFFFFFFFF;
      for (uint32_t h : d.in) if (team_id(h) == holder_id) holder = h;
      priority = pot1_priority(holder, entrants, groups);
    }
    Xorshift128 rng;
    rng.s = d.state;
    const auto res = draw_groups(entrants, groups, priority, rng);
    const bool good = res && *res == d.out;
    ok += good;
    std::printf("draw reg %d: %u groups, %s\n", d.reg, groups, good ? "match" : "MISMATCH");
    const auto& show = res ? *res : d.out;
    for (size_t i = 0; i < show.size(); ++i) {
      if (i % 4 == 0) std::printf(" group %zu\n", i / 4);
      std::printf("  %08x team %u %s\n", show[i], team_id(show[i]), name_of(show[i]).c_str());
    }
  }
  std::printf("groups: %d of %zu match\n", ok, draws.size());
  return ok == int(draws.size()) && !draws.empty() ? 0 : 1;
} catch (const std::exception& e) {
  std::fprintf(stderr, "groups failed: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
