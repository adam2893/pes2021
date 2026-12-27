// K6d: the creation BuildSeason (ml::run_creation_build) on the constructed World (platform::construct_world, base = the probe's BuildSeason
// entry dump) against the probe's BuildSeason return dump, for probe 58 (Arsenal) and probe 60 (club 139, Argentine league), with a dependency report: the constructed inputs that differ from the entry dump,
// the fields still taken from the dump, and every output difference with the inputs it depends on. Needs PES_DATA and PES_PRIVATE (77
// otherwise).
//
// The build on the constructed World starts from the constructor's own generator (construct_world's S0, with the career's coach from the
// entry dump as a setting), asserted equal to the probe log's S0; the control build on the dump World starts from the log's S0. Since K7 (2026-11-25) the squad, loan, wage and contract fields equal the entry dump.
// The match and day tables are dump-sourced too but empty at BuildSeason entry. Measured 2026-11-22: the
// constructed inputs differ from the dump in team.roster and team.slots (K4: national squads not picked) and in the stand-ins, on
// both careers, and none of these changes the build's output on either career (observed, not proven).
//
// Asserted:
//   - control: the same build on the dump World ends at S1;
//   - inputs: the non-stand-in constructed fields that differ from the entry dump are exactly kInputDiff (a new input difference fails);
//   - outputs: the build's output fields that differ from the return dump are exactly those in kDependsOn (none on probe 58), and the
//     generator ends at S1.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/career_population.h"
#include "ml/season_creation.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

// One career: probe number and its user club's Team.bin id. Returns false when the probe's files are missing.
static bool check(const char* data, const char* priv, int probe, uint32_t club, uint32_t seed) {
  const std::string P = std::to_string(probe), dir = std::string(priv) + "/probe" + P + "/";
  auto slurp = [](const std::string& p) { std::ifstream f(p, std::ios::binary); return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {}); };
  const auto bsd = slurp(dir + "edit" + P + "_bs.bin"), rtd = slurp(dir + "edit" + P + "_ret.bin");
  if (bsd.empty() || rtd.empty()) { std::printf("probe %d missing: skipped\n", probe); return false; }
  std::printf("== probe %d (club %u)\n", probe, club);
  std::array<uint32_t, 4> s0{}, s1{};
  std::ifstream lg(dir + "run" + P + ".log");
  for (std::string l; std::getline(lg, l);)
    for (auto [tag, dst] : {std::pair{"S0 ", &s0}, std::pair{"S1 ", &s1}})
      if (l.rfind(tag, 0) == 0) { std::istringstream in(l.substr(3)); for (auto& v : *dst) { std::string x; in >> x; v = uint32_t(std::stoul(x, nullptr, 16)); } }
  const ml::World base = platform::load_ml_world(bsd), ref = platform::load_ml_world(rtd);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  auto t = platform::read_ml_tables(exe);
  t.competitions.derbies = platform::read_derbies(data);
  vfs::Vfs v;
  v.mount_game(data);
  // the career's coach, a creation setting (EditData +0x17B54D4: index | id << 32; the constructor takes the id)
  const uint32_t coach = uint32_t(bsd[0x17B54D8] | bsd[0x17B54D9] << 8 | bsd[0x17B54DA] << 16 | uint32_t(bsd[0x17B54DB]) << 24);
  // the budget level, a creation setting (EditData byte +0x1789487)
  const auto c = platform::construct_world(v, exe, club, seed, base, {coach, bsd[0x1789487], bsd[0x1789466] != 0});
  CHECK(c.ok());
  CHECK(c.provenance.at("finance.level") == platform::Source::Derived);
  // S0 from the constructor: the setup's draws from the contract remap to BuildSeason entry, the creation job's included (coach picks).
  {
    const bool same = c.s0 && c.rng_s0.s == s0;
    std::printf("constructor S0 (coach %u, %zu coaches shuffled): %08x %08x %08x %08x, log S0 %08x %08x %08x %08x: %s\n", coach,
                c.creation_job.shuffled, c.rng_s0.s[0], c.rng_s0.s[1], c.rng_s0.s[2], c.rng_s0.s[3], s0[0], s0[1], s0[2], s0[3], same ? "equal" : "DIFFERENT");
    CHECK(same);
  }
  // The standard constructor without a captured career: an empty base World and only the career's settings (club, clock seed, coach,
  // budget level). No field may be dump-sourced, and the World must equal the one built over the dump base in every field (so nothing
  // is inherited from the base), with the same S0 and the same generator after the build.
  {
    const auto c0 = platform::construct_world(v, exe, club, seed, ml::World{}, {coach, bsd[0x1789487], bsd[0x1789466] != 0});
    CHECK(c0.ok());
    size_t dump = 0;
    for (const auto& [f, src] : c0.provenance)
      if (src == platform::Source::Dump) { ++dump; std::printf("FAIL dump-sourced without a base: %s\n", f.c_str()); }
    size_t diff = 0, fields = 0;
    for (const auto& f : ml::compare_worlds(c.world, c0.world).fields) {
      ++fields;
      if (!f.same()) { ++diff; std::printf("FAIL base-dependent field %s: %zu of %zu equal\n", f.field.c_str(), f.equal, f.compared); }
    }
    std::printf("constructed without a career dump: %zu dump-sourced fields, %zu of %zu fields differ from the base-built World, S0 %s, "
                "generator after the build %s\n", dump, diff, fields, c0.rng_s0.s == c.rng_s0.s ? "equal" : "DIFFERENT",
                c0.rng.s == c.rng.s ? "equal" : "DIFFERENT");
    for (const auto& n : c0.notes) std::printf("  note (no base): %s\n", n.c_str());
    CHECK(dump == 0 && diff == 0 && c0.rng_s0.s == c.rng_s0.s && c0.rng.s == c.rng.s);
  }
  // The user league regulation (ml::user_region, the rule of 0x141510160 on the load-time table) against EditData +0x1789400.
  {
    const auto ur = ml::user_region(c.load_regulations, club);
    const int want = int16_t(bsd[0x1789400] | bsd[0x1789401] << 8);
    std::printf("user league regulation: rule %d, dump %d; league region %d, newface list %d\n", ur.user_league, want, ur.league_region, ur.newface_region);
    CHECK(ur.user_league == want);
  }

  // Inputs: the constructed World before the build (constructed without the coach, so construct_world stops at BuildSeason entry)
  // against the entry dump.
  const auto cin = platform::construct_world(v, exe, club, seed, base);
  const auto din = ml::compare_worlds(base, cin.world, cin.stand_ins());
  std::set<std::string> in_diff;
  std::printf("inputs (constructed vs BuildSeason entry), differing fields:\n");
  for (const auto& f : din.fields)
    if (!f.same()) {
      const auto src = cin.provenance.at(f.field);
      if (src != platform::Source::StandIn) in_diff.insert(f.field);  // stand-ins are declared placeholders; listed, not asserted
      std::printf("  %-26s %6zu of %6zu equal  source %s\n", f.field.c_str(), f.equal, f.compared, platform::source_name(src));
    }
  // What the constructed World still takes from the dump (equal to the entry dump by construction): the build's remaining dump inputs.
  std::printf("dump-sourced fields of the constructed World:");
  for (const auto& [field, src] : c.provenance)
    if (src == platform::Source::Dump) std::printf(" %s (%s)", field.c_str(), c.pending.count(field) ? c.pending.at(field).c_str() : "?");
  std::printf("\n");
  // The documented constructor gaps (construct_world_test kKnownDiff and the stand-ins), measured 2026-11-22.
  // Empty since 2026-11-27: the national squads (rosters, slots, captains of all 102) and the load's 40-slot fill of the clubs no setup
  // step rebuilds (555 of 555 club slot tables) are built, so no constructed input field differs from the entry dump.
  std::set<std::string> kInputDiff = {};
  {
    size_t clubs = 0, equal = 0;
    auto cap = [](const ml::World& w, const ml::Team& t) -> int64_t {
      return t.captain < t.roster.size() ? int64_t(w.players[t.roster[t.captain]].id30) : -1;
    };
    for (const auto& a : base.teams)
      if (const auto* g = cin.world.team_of(a.handle); g && ml::is_club_team(a)) { ++clubs; equal += cap(base, a) == cap(cin.world, *g); }
    std::printf("club captains (constructed vs BuildSeason entry): %zu of %zu equal\n", equal, clubs);
    CHECK(clubs > 500 && equal == clubs);
    // K4: the national squads (ml/national_squads.h) against the entry dump: roster ids in order, the 40 slots, the captain
    size_t nat = 0, nat_eq = 0, club_slots = 0, club_slots_eq = 0;
    for (const auto& a : base.teams) {
      const auto* g = cin.world.team_of(a.handle);
      if (!g) continue;
      std::vector<uint32_t> ra, rg;
      for (uint32_t i : a.roster) ra.push_back(base.players[i].id30);
      for (uint32_t i : g->roster) rg.push_back(cin.world.players[i].id30);
      if (a.national) { ++nat; nat_eq += ra == rg && a.slots == g->slots && cap(base, a) == cap(cin.world, *g); }
      else if (ml::is_club_team(a)) { ++club_slots; club_slots_eq += a.slots == g->slots; }
    }
    std::printf("national squads (roster order, slots, captain): %zu of %zu equal; club slots %zu of %zu equal\n", nat_eq, nat, club_slots_eq, club_slots);
    CHECK(nat == 102 && nat_eq == nat && club_slots > 500 && club_slots_eq == club_slots);
  }
  std::printf("finance: fans %u / %u, rank %d %d %d / %d %d %d, season a %d / %d, b %d / %d\n", cin.world.finance.fans, base.finance.fans,
              cin.world.finance.has_rank, cin.world.finance.rank_byte, cin.world.finance.rank_pos, base.finance.has_rank, base.finance.rank_byte,
              base.finance.rank_pos, c.world.finance.season_a, base.finance.season_a, c.world.finance.season_b, base.finance.season_b);
  CHECK(c.world.finance.season_a == base.finance.season_a && c.world.finance.season_b == base.finance.season_b);
  // the creation job's finance block (ml::reset_club_finance) and the fields outside it, with the coach, against the BuildSeason-entry dump
  for (const auto& f : ml::compare_worlds(base, c.world, c.stand_ins()).fields)
    if (f.field.rfind("finance.", 0) == 0) {
      if (!f.same()) std::printf("FAIL %s %zu of %zu equal (source %s)\n", f.field.c_str(), f.equal, f.compared, platform::source_name(c.provenance.at(f.field)));
      CHECK(f.same());
    }
  for (const auto& f : in_diff) if (!kInputDiff.count(f)) std::printf("FAIL new input difference %s\n", f.c_str());
  CHECK(in_diff == kInputDiff);

  // control: from the log's S0; the constructed World: from the constructor's own generator (equal to it, checked above)
  auto run = [&](ml::World w, const char* label, bool own = false) {
    competition::Xorshift128 rng;
    rng.s = own ? c.rng_s0.s : s0;
    const auto rep = ml::run_creation_build(w, t, rng, 2020);
    std::printf("%s: %zu entries, %zu records (%zu undated); generator %s\n", label, rep.entries.size(), rep.records_filed, rep.undated,
                rng.s == s1 ? "= S1" : "differs from S1");
    return std::pair{w, rng.s == s1};
  };
  const auto [ctl, ctl_s1] = run(base, "control (entry dump)");
  CHECK(ctl_s1);
  // The constructor ran the build itself (S0 held): its World is the build's output and its generator the build's end.
  const ml::World& got = c.world;
  const bool got_s1 = c.rng.s == s1;
  std::printf("constructed (construct_world ran BuildSeason from its S0: %zu entries, %zu records): generator %s\n", c.build.entries.size(),
              c.build.records_filed, got_s1 ? "= S1" : "differs from S1");

  // Outputs: the build's fields (match, competition, calendar) against the return dump. The inputs above are excluded: they are not
  // written by the build and their differences are already reported.
  const auto dout = ml::compare_worlds(ref, got, c.stand_ins());
  std::set<std::string> out_diff;
  std::printf("outputs (build on constructed vs BuildSeason return):\n");
  for (const auto& f : dout.fields) {
    const bool build = f.field.rfind("match.", 0) == 0 || f.field.rfind("competition.", 0) == 0 || f.field == "calendar.day_matches";
    if (!build || f.field == "competition.next_entrants") continue;
    const bool ok = f.field == "calendar.day_matches" ? f.only_ref == 0 && f.only_got == 0 && f.equal + 1 >= f.compared : f.same();
    std::printf("  %-26s %6zu of %6zu equal%s\n", f.field.c_str(), f.equal, f.compared, ok ? "" : "  <-");
    if (!ok) out_diff.insert(f.field);
  }
  // Each output difference and the constructed inputs it depends on (see docs/ml-constructor-plan-2026-11-20.md section 25).
  const std::map<std::string, std::set<std::string>> kDependsOn = {};
  for (const auto& f : out_diff) if (!kDependsOn.count(f)) std::printf("FAIL output difference %s has no documented dependency\n", f.c_str());
  for (const auto& [f, deps] : kDependsOn) CHECK(out_diff.count(f));
  CHECK(out_diff.size() == kDependsOn.size());
  CHECK(got_s1);
  // CR-2 (docs/calendar-refill-proposal-2026-12-13.md): the creation fill's dated day table equals the return dump's, slot for slot.
  {
    size_t rows = 0, rows_eq = 0;
    int first_bad = -1;
    for (size_t i = 0; i < ref.calendar.size() && i < got.calendar.size(); ++i) {
      ++rows;
      if (ref.calendar[i] == got.calendar[i]) ++rows_eq;
      else if (first_bad < 0) first_bad = int(i);
    }
    std::printf("calendar (dated slots, constructed vs BuildSeason return): %zu of %zu rows equal (sizes %zu / %zu)", rows_eq, rows,
                ref.calendar.size(), got.calendar.size());
    if (first_bad >= 0) {
      std::printf("; first different row %d:", first_bad);
      for (size_t k = 0; k < 18; ++k) {
        const auto &a = ref.calendar[size_t(first_bad)][k], &b = got.calendar[size_t(first_bad)][k];
        if (!(a == b)) std::printf(" [%zu] %x/%x/%08x vs %x/%x/%08x", k, a.type, a.param, a.date, b.type, b.param, b.date);
      }
    }
    std::printf("\n");
    CHECK(rows == ml::kCalendarRows && ref.calendar.size() == got.calendar.size() && rows_eq == rows);
  }
  // Sensitivity: the build reads the constructed state, not a copy of the dump. Reversing the constructed club ranking must change it.
  {
    ml::World w = platform::construct_world(v, exe, club, seed, base).world;  // no coach: not built
    std::reverse(w.club_ranking.begin(), w.club_ranking.end());
    const auto [pw, ps1] = run(w, "constructed, club ranking reversed", true);
    const auto* rt = [&]() -> const ml::FieldStat* { static ml::WorldDiff d; d = ml::compare_worlds(ref, pw, c.stand_ins());
      for (const auto& f : d.fields) if (f.field == "competition.reg_teams") return &f; return nullptr; }();
    CHECK(rt && !rt->same());
  }
  return true;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  // seed words at the contract remap, recovered from each entry dump's 9,596 drawn contract years (oracle_prod seed; the only word of 2^32);
  // the remap's final generator reaches the logged S0 after 19,398 (probe 58) and 19,546 (probe 60) further steps
  if (!check(data, priv, 58, 101, 0x049DA7B3)) return 77;  // probe 58: Arsenal (Team.bin id 101)
  check(data, priv, 60, 139, 0x0693FE32);      // probe 60: club 139 of the Argentine league (reg 30)
  std::printf(fails ? "FAILED\n" : "creation_constructed ok\n");
  return fails ? 1 : 0;
}
