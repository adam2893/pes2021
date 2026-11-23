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
#include "competition/continental_draw.h"
#include "competition/knockout_draw.h"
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
// League regulations (main rows) in file order. Returns team id -> area of the first league that lists the club;
// `top` (optional) gets area -> first league regulation id.
std::map<uint32_t, int> league_areas(const std::vector<pesdb::CompetitionRegulation>& regs,
                                     const std::map<int, const pesdb::Competition*>& comp_by_id,
                                     const std::vector<pesdb::CompetitionEntry>& entries, std::map<int, int>* top_out = nullptr) {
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
  std::map<uint32_t, int> area_of_team;
  for (const auto* r : leagues) {
    const int area = comp_by_id.at(r->comp_id)->area;
    for (const auto& e : entries)
      if (e.comp_id == r->comp_id) area_of_team.emplace(e.team_id, area);
  }
  if (top_out) *top_out = top;
  return area_of_team;
}

// Association keys of the UEFA drawers: team id -> top league regulation id of the club's league area.
std::map<uint32_t, int> league_keys(const std::vector<pesdb::CompetitionRegulation>& regs,
                                    const std::map<int, const pesdb::Competition*>& comp_by_id,
                                    const std::vector<pesdb::CompetitionEntry>& entries) {
  std::map<int, int> top;
  auto keys = league_areas(regs, comp_by_id, entries, &top);
  for (auto& [t, k] : keys) k = top.at(k);
  return keys;
}

// Club ranks from the game files: strengths over the ML club records in record order (ml_club_records). A records
// fixture (RECORD lines) overrides the order when given.
std::map<uint32_t, uint32_t> club_ranks(const pes::vfs::Vfs& vfs, const std::string& exe, const std::string& records_path) {
  const auto strengths = compute_club_strengths(vfs, exe);
  std::vector<ClubStrength> clubs;
  auto push = [&](uint32_t id, uint32_t idx) {
    const auto it = strengths.find(id);
    clubs.push_back({(id << 14) | idx, it == strengths.end() ? 0 : it->second});
  };
  if (records_path.empty()) {
    const auto recs = ml_club_records(vfs, exe);
    for (size_t i = 0; i < recs.size(); ++i) push(recs[i], uint32_t(i));
  } else {
    std::ifstream f(records_path);
    if (!f) throw std::runtime_error("cannot read " + records_path);
    std::string tag;
    while (f >> tag) {
      if (tag != "RECORD") { f.ignore(1 << 16, '\n'); continue; }
      uint32_t id, idx, flags, b41c;
      f >> id >> idx >> flags >> b41c;
      if (flags != 0 || b41c == 123) continue;
      push(id, idx);
    }
  }
  const auto order = rank_clubs(clubs);
  std::map<uint32_t, uint32_t> rank_of;
  for (size_t i = 0; i < order.size(); ++i) rank_of[order[i]] = uint32_t(i + 1);
  return rank_of;
}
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

  const auto league_of_team = league_keys(regs, comp_by_id, entries);
  const auto league_area = league_areas(regs, comp_by_id, entries);

  const auto rank_of = club_ranks(vfs, exe, records_path);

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
      // Super cup champions from the files: slot 1 of the national super cup (the game's list order puts it first, or
      // second for Spain, where the code reads entry 1), if the club plays in a league of that country.
      // shortcut: any league of the area, not only its first.
      std::vector<uint32_t> champs;
      for (int32_t nation : kChampionCountryOrder) {
        uint32_t champ = kInvalidTeamHandle;
        const int idx = country_index(nation);
        for (const auto& c : comps)
          if (idx >= 0 && contains(c.code, "_SUPER_CUP") && c.area == idx)
            for (const auto& e : entries)
              if (e.comp_id == c.id && e.slot == 1 && league_area.count(e.team_id) && league_area.at(e.team_id) == idx)
                for (uint32_t h : d.in) if (team_id(h) == e.team_id) champ = h;
        champs.push_back(champ);
      }
      priority = pot1_priority(holder, entrants, groups, champs);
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

// Knockout draws (regs 4 and 6) from a KOIN/KOOUT capture: keys from the game files, pairing as the drawer does.
int run_knockouts(const std::string& data_dir, const std::string& capture_path) try {
  std::ifstream f(capture_path);
  if (!f) throw std::runtime_error("cannot read " + capture_path);
  std::map<int, std::vector<uint32_t>> in, want;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag, x;
    int reg;
    if (!(is >> tag >> reg) || (tag != "KOIN" && tag != "KOOUT")) continue;
    auto& v = tag == "KOIN" ? in[reg] : want[reg];
    while (is >> x) v.push_back(uint32_t(std::stoul(x, nullptr, 16)));
  }
  pes::vfs::Vfs vfs;
  vfs.mount_game(data_dir);
  const auto teams = table<pesdb::Team>(vfs, "Team", pesdb::parse_teams);
  const auto comps = table<pesdb::Competition>(vfs, "Competition", pesdb::parse_competitions);
  const auto entries = table<pesdb::CompetitionEntry>(vfs, "CompetitionEntry", pesdb::parse_entries);
  const auto regs = table<pesdb::CompetitionRegulation>(vfs, "CompetitionRegulation", pesdb::parse_regulations);
  std::map<uint32_t, const pesdb::Team*> team_by_id;
  for (const auto& t : teams) team_by_id[t.id] = &t;
  std::map<int, const pesdb::Competition*> comp_by_id;
  for (const auto& c : comps) comp_by_id[c.id] = &c;
  const auto league_of_team = league_keys(regs, comp_by_id, entries);

  int ok = 0, total = 0;
  for (const auto& [reg, list] : in) {
    if (reg != 4 && reg != 6) continue;  // the capture can also hold regs 8, 9 and 15 (other drawers)
    // Group count from the group stage regulation (reg 4 follows reg 3, reg 6 follows reg 5).
    unsigned groups = 0;
    for (const auto& r : regs) if (r.id == reg - 1) groups = r.teams / 4;
    std::vector<KnockoutTeam> keyed;
    for (uint32_t h : list) {
      const auto t = team_by_id.find(team_id(h));
      if (t == team_by_id.end()) throw std::runtime_error("unknown team in knockout input");
      const auto lg = league_of_team.find(t->second->id);
      if (lg != league_of_team.end()) keyed.push_back({h, 0, 0xFFFF, uint16_t(lg->second)});
      else keyed.push_back({h, 0, uint16_t(t->second->country), 0xFFFF});
    }
    std::vector<KnockoutTeam> a, b;
    knockout_lists(keyed, groups, a, b);
    const auto got = pair_knockout(a, b);
    const bool good = got && want.count(reg) && *got == want[reg];
    ++total;
    ok += good;
    std::printf("knockout reg %d: %u groups, %zu clubs, %s\n", reg, groups, list.size(), good ? "match" : "MISMATCH");
    if (got)
      for (size_t i = 0; i + 1 < got->size(); i += 2) {
        auto name = [&](uint32_t h) { const auto t = team_by_id.find(team_id(h)); return t == team_by_id.end() ? std::string("?") : t->second->name; };
        std::printf("  %s v %s\n", name((*got)[i]).c_str(), name((*got)[i + 1]).c_str());
      }
  }
  std::printf("knockouts: %d of %d match\n", ok, total);
  return ok == total && total ? 0 : 1;
} catch (const std::exception& e) {
  std::fprintf(stderr, "knockouts failed: %s\n", e.what());
  return 1;
}

// Libertadores and AFC draws (regs 8, 15, 9) from a STATE/IN/OUT/STATE_AFTER capture, run in capture order.
int run_continental(const std::string& data_dir, const std::string& capture_path, const std::string& records_path) try {
  struct D { int reg = 0; std::vector<uint32_t> in, out; std::array<uint32_t, 4> s0{}, s1{}; };
  std::vector<D> draws;
  {
    std::ifstream f(capture_path);
    if (!f) throw std::runtime_error("cannot read " + capture_path);
    std::string line;
    while (std::getline(f, line)) {
      std::istringstream is(line);
      std::string tag, x;
      is >> tag;
      if (tag == "DRAW") { draws.emplace_back(); is >> draws.back().reg; continue; }
      if (draws.empty()) continue;
      std::vector<uint32_t> v;
      while (is >> x) v.push_back(uint32_t(std::stoul(x, nullptr, 16)));
      if (tag == "IN") draws.back().in = v;
      else if (tag == "OUT") draws.back().out = v;
      else if ((tag == "STATE" || tag == "STATE_AFTER") && v.size() == 4)
        std::copy(v.begin(), v.end(), (tag == "STATE" ? draws.back().s0 : draws.back().s1).begin());
    }
  }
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
  const auto area_of = league_areas(regs, comp_by_id, entries);
  auto assoc = [&](uint32_t h) {
    const auto t = team_by_id.find(team_id(h));
    if (t == team_by_id.end()) throw std::runtime_error("unknown team in continental draw");
    const auto a = area_of.find(t->second->id);
    return continental_association(a == area_of.end() ? -1 : a->second, int32_t(t->second->country));
  };
  std::map<uint32_t, uint32_t> rank_of;
  std::vector<uint32_t> reg8_in;
  int ok = 0;
  for (const auto& d : draws) {
    Xorshift128 rng;
    rng.s = d.s0;
    std::vector<uint32_t> got;
    // shortcut: group counts from the list size (reg 8: ties of 2, reg 15: 4 groups per half, reg 9: groups of 4);
    // the game reads them from regulation +0x307 (4, 8 >> 1, 8 in probe 24).
    if (d.reg == 8) { got = deal_by_association(d.in, unsigned(d.in.size() / 2), assoc, rng); reg8_in = d.in; }
    else if (d.reg == 15) got = deal_halves(d.in, unsigned(d.in.size() / 8), assoc, rng);
    else if (d.reg == 9) {
      if (rank_of.empty()) rank_of = club_ranks(vfs, exe, records_path);
      auto rank = [&](uint32_t h) { const auto r = rank_of.find(h); return r == rank_of.end() ? 0xFFFFFFFFu : r->second; };
      std::vector<uint32_t> first, second;
      for (uint32_t h : d.in)
        (std::find(reg8_in.begin(), reg8_in.end(), h) == reg8_in.end() ? first : second).push_back(h);
      sort_by_club_rank(first, rank);
      sort_by_club_rank(second, rank);
      first.insert(first.end(), second.begin(), second.end());
      got = place_by_association(first, unsigned(d.in.size() / 4), assoc, rng);
    } else continue;
    const bool list_ok = got == d.out, state_ok = rng.s == d.s1;
    ok += list_ok && state_ok;
    std::printf("continental reg %d: %zu clubs, list %s, state %s\n", d.reg, d.in.size(), list_ok ? "match" : "MISMATCH",
                state_ok ? "match" : "MISMATCH");
  }
  std::printf("continental: %d of %zu match\n", ok, draws.size());
  return ok == int(draws.size()) && !draws.empty() ? 0 : 1;
} catch (const std::exception& e) {
  std::fprintf(stderr, "continental failed: %s\n", e.what());
  return 1;
}

}  // namespace pes::platform
