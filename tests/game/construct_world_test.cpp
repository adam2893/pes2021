// K5w/K5b: the hybrid World of platform::construct_world (constructor K1-K5b plus declared dump-sourced groups) against the probe 52 creation
// boundary (Arsenal run 1, 1 July 2020), through ml::compare_worlds. The dump is the expected result and the base of the dump-sourced groups.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted:
//   - the World validates, every compare_worlds field has a provenance, and every dump-sourced field equals the reference (a plain copy);
//   - constructed fields that differ are only the documented ones (kKnownDiff: K3, K4, K6 and the stand-ins), so a new mismatch fails;
//   - K5b: the regulation fields equal probe 57's dump at the first BuildSeason entry, and the national ranking rule reproduces that dump's
//     ranking from its own strengths (skipped when probe 57 is absent);
//   - provenance holds under perturbation: a constructed field changed in the base does not reach the constructed World (nothing constructed
//     is overwritten from the dump), a dump-sourced field changed in the base does, and a change to either side shows up in the diff of
//     that field with its source unchanged.
#include <array>
#include <cstdio>
#include <map>
#include <cstdlib>
#include <fstream>
#include <algorithm>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/regulation_setup.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "scout/club_plan.h"
#include "vfs/vfs.h"

using namespace pes;
// The generator's seed word at probe 52's contract remap, recovered from the dump's 9,596 drawn contract years (oracle_prod seed: the only
// word of 2^32 that gives all of them).
constexpr uint64_t kSeed52 = 0x0005820F;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const ml::FieldStat* field(const ml::WorldDiff& d, const std::string& f) {
  for (const auto& s : d.fields)
    if (s.field == f) return &s;
  return nullptr;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  std::ifstream f(std::string(priv) + "/probe52/run1_edit52_dd.bin", std::ios::binary);
  std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  if (e.empty()) { std::printf("probe 52 dump missing: skipped\n"); return 77; }
  const ml::World ref = platform::load_ml_world(e);
  vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";

  const auto c = platform::construct_world(v, exe, 101, kSeed52, ref);
  const auto d = ml::compare_worlds(ref, c.world, c.stand_ins());
  std::printf("%s", platform::provenance_report(c, d).c_str());
  CHECK(c.ok());
  CHECK(c.load_regulations.size() == 214 && c.world.regs.size() == 199);  // phases kept apart
  for (const auto& s : d.fields) {
    const auto p = c.provenance.find(s.field);
    CHECK(p != c.provenance.end());
    if (p != c.provenance.end() && p->second == platform::Source::Dump && !s.same()) std::printf("FAIL dump-sourced %s differs\n", s.field.c_str());
    if (p != c.provenance.end() && p->second == platform::Source::Dump) CHECK(s.same());
  }
  // The documented differences (K4: national rosters and maps not picked, the user club's
  // mode 1 rebuild; the stand-ins; K6: the regulation fields hold the setup's state at the first BuildSeason entry, and BuildSeason (not
  // ported) fills 43 more lists and changes w300, w304 and the counts before the creation boundary; probe 57 attributes every change).
  // Measured 2026-11-22; since K7 (2026-11-25) the player squad, loan, wage and contract fields equal the dump for every player, so they are
  // not in the set: a constructed field outside it that differs is new and fails.
  // Since 2026-11-27 (the national squad pick, ml/national_squads.h, and the load's 40-slot fill) team.roster, team.slots and team.captain
  // equal the dump on all 659 teams.
  const std::set<std::string> kKnownDiff = {
                                            "competition.regs", "competition.reg_words", "competition.reg_teams", "competition.reg2_teams",
                                            "competition.league_keys"};
  for (const auto& s : d.fields) {
    const auto src = c.provenance.at(s.field);
    if (s.same() || src == platform::Source::Dump || src == platform::Source::StandIn) continue;
    if (!kKnownDiff.count(s.field)) std::printf("FAIL undocumented difference in constructed field %s\n", s.field.c_str());
    CHECK(kKnownDiff.count(s.field));
  }

  {  // K8: the captain (formation +0x251) of every club, as a player id: the PlayerAssignment captain, kept through the setup's lineup steps
    size_t clubs = 0, equal = 0, national_diff = 0, other_diff = 0;
    auto cap = [](const ml::World& w, const ml::Team& t) -> int64_t {
      return t.captain < t.roster.size() ? int64_t(w.players[t.roster[t.captain]].id30) : -1;
    };
    for (const auto& a : ref.teams) {
      const auto* g = c.world.team_of(a.handle);
      if (!g) continue;
      const bool same = cap(ref, a) == cap(c.world, *g);
      if (ml::is_club_team(a)) { ++clubs; equal += same; if (!same) std::printf("FAIL club %u captain differs\n", a.handle >> 14); }
      else if (!same) (a.national ? national_diff : other_diff) += 1;
    }
    std::printf("captains: clubs %zu of %zu equal; national teams differing %zu (K4); other teams differing %zu\n", equal, clubs, national_diff, other_diff);
    CHECK(clubs > 500 && equal == clubs && other_diff == 0);
  }
  {  // K7b: the squad meter, entry by entry (player id -> value)
    std::map<uint32_t, int> mr, mg;
    for (const auto& [i, v, loan] : ref.squad_meter.rows) if (i < ref.players.size()) mr[ref.players[i].id30] = v;
    for (const auto& [i, v, loan] : c.world.squad_meter.rows) if (i < c.world.players.size()) mg[c.world.players[i].id30] = v;
    std::printf("squad meter: reference %zu entries, built %zu\n", mr.size(), mg.size());
    for (const auto& [id, v] : mg) if (!mr.count(id)) std::printf("  built only: player %u value %d\n", id, v);
    for (const auto& [id, v] : mr) if (!mg.count(id)) std::printf("  reference only: player %u value %d\n", id, v);
  }
  // K5b: the regulation fields equal probe 57's dump at the first BuildSeason entry (Arsenal, same settings: the setup has finished, the
  // season build has not started). The national ranking's rule (ml::build_nation_ranking) reproduces that dump's ranking from the strengths
  // stored in its own entries (+8), taken in team record order; the strengths themselves need the national squads (K4, not ported).
  {
    std::ifstream fb(std::string(priv) + "/probe57/edit57_bs.bin", std::ios::binary);
    std::vector<uint8_t> eb((std::istreambuf_iterator<char>(fb)), {});
    if (eb.empty()) {
      std::printf("probe 57 BuildSeason-entry dump missing: K5b check skipped\n");
    } else {
      const ml::World bs = platform::load_ml_world(eb);
      const auto db = ml::compare_worlds(bs, c.world, c.stand_ins());
      for (const char* f : {"competition.regs", "competition.reg_words", "competition.reg_teams", "competition.reg2_teams", "competition.league_keys"}) {
        const auto* s = field(db, f);
        if (s) std::printf("K5b vs probe 57 BuildSeason entry: %-26s %6zu of %6zu equal\n", f, s->equal, s->compared);
        CHECK(s && s->same());
      }
      CHECK(c.setup_regulations.size() == 199);
      auto u32 = [&](size_t o) { return uint32_t(eb[o]) | uint32_t(eb[o + 1]) << 8 | uint32_t(eb[o + 2]) << 16 | uint32_t(eb[o + 3]) << 24; };
      std::vector<std::pair<uint32_t, uint32_t>> in;  // national ranking entries (+0x167348C, 16 bytes, count +0x1674D8C): handle, strength (+8)
      for (size_t k = 0, n = u32(0x1674D8C); k < n && k < 400; ++k) in.push_back({u32(0x167348C + 16 * k), u32(0x167348C + 16 * k + 8) & 0xFFFF});
      std::sort(in.begin(), in.end(), [](const auto& a, const auto& b) { return (a.first & 0x3FFF) < (b.first & 0x3FFF); });
      const bool rule = !in.empty() && ml::build_nation_ranking(in) == bs.nation_ranking;
      std::printf("K5b national ranking rule on probe 57's strengths: %zu nations, %s\n", in.size(), rule ? "equal" : "DIFFERENT");
      CHECK(rule);
      // K4: the national squad pick (ml/national_squads.h) against the same dump: roster order, squad numbers (team +0x29A), the 40 slots
      // and the captain of all 102 national teams, and the national ranking built from the picked squads.
      size_t nat = 0, roster_eq = 0, num_eq = 0, slots_eq = 0, cap_eq = 0;
      std::map<uint32_t, const ml::Team*> ref_team;
      for (const auto& t : bs.teams) ref_team[t.handle] = &t;
      for (size_t ti = 0; ti < c.world.teams.size(); ++ti) {
        const auto& t = c.world.teams[ti];
        if (!t.national) continue;
        ++nat;
        const auto it = ref_team.find(t.handle);
        if (it == ref_team.end()) continue;
        const ml::Team& r = *it->second;
        std::vector<uint32_t> ids, rids;
        for (uint32_t i : t.roster) ids.push_back(c.world.players[i].id30);
        for (uint32_t i : r.roster) rids.push_back(bs.players[i].id30);
        const bool req = ids == rids;
        roster_eq += req;
        const size_t o = 0xADF4BC + size_t(r.handle & 0x3FFF) * 0x690;
        std::vector<uint16_t> rn;
        for (size_t k = 0; k < r.roster.size(); ++k) rn.push_back(uint16_t(eb[o + 0x29A + 2 * k] | eb[o + 0x29B + 2 * k] << 8));
        std::vector<uint16_t> numbers;
        for (uint32_t i : t.roster) numbers.push_back(c.world.players[i].nation_shirt);
        num_eq += numbers == rn;
        slots_eq += req && t.slots == r.slots;
        cap_eq += req && t.captain == r.captain;
        if (!req && nat - roster_eq <= 3) {
          std::printf("  national %u: built", t.handle >> 14);
          for (uint32_t id : ids) std::printf(" %u", id);
          std::printf("\n          reference");
          for (uint32_t id : rids) std::printf(" %u", id);
          std::printf("\n");
        }
      }
      const bool nr = c.world.nation_ranking == bs.nation_ranking;
      std::printf("K4 national squads vs probe 57 BuildSeason entry: %zu teams, rosters %zu, numbers %zu, slots %zu, captains %zu equal; "
                  "mode 3 %zu, short %zu; national ranking %s\n", nat, roster_eq, num_eq, slots_eq, cap_eq, c.national.mode3,
                  c.national.short_squads, nr ? "equal" : "DIFFERENT");
      CHECK(nat == 102 && roster_eq == nat && num_eq == nat && slots_eq == nat && cap_eq == nat && nr);
    }
  }

  // K8: the January-start calendar (probe 52 run 3, Vasco da Gama, team 136; the creation-boundary menu dump): the creation date and every
  // calendar event the constructor builds from the exe table equal the dump.
  {
    std::ifstream fv(std::string(priv) + "/probe52/run3_edit52_menu.bin", std::ios::binary);
    std::vector<uint8_t> ev((std::istreambuf_iterator<char>(fv)), {});
    if (ev.empty()) {
      std::printf("probe 52 run 3 dump missing: January calendar check skipped\n");
    } else {
      const ml::World vb = platform::load_ml_world(ev);
      const auto cv = platform::construct_world(v, exe, 136, kSeed52, vb);
      const auto dv = ml::compare_worlds(vb, cv.world, cv.stand_ins());
      for (const char* f : {"calendar.date", "calendar.day", "calendar.year", "calendar.slots"}) {
        const auto* s = field(dv, f);
        if (s) std::printf("January calendar (probe 52 run 3): %-22s %6zu of %6zu equal\n", f, s->equal, s->compared);
        CHECK(s && s->same());
      }
    }
  }
  // K8: the setup's generator after FUN_1412E2F50 (the contract remap, every record's growth word, the user club's training draws),
  // for the seeds of probes 65 and 65b (Arsenal; the generator words at MLSetup_Run entry), against the state those probes logged at
  // FUN_1412E2F50's return (run65.log boundary 23, run65b.log boundary 4).
  {
    struct Case { uint32_t seed; std::array<uint32_t, 4> want; };
    for (const Case& k : {Case{0x00144609u, {0x15E1BB7Cu, 0xFAC51471u, 0x9E42F015u, 0x37C4C764u}},
                          Case{0x0003CE68u, {0x3F982801u, 0xBE7DCA10u, 0x891376E2u, 0x12B10FF2u}}}) {
      const auto cg = platform::construct_world(v, exe, 101, k.seed, ref);
      const bool same = cg.rng_growth.s == k.want;
      std::printf("generator after FUN_1412E2F50, seed %08x: %08x %08x %08x %08x %s\n", k.seed, cg.rng_growth.s[0], cg.rng_growth.s[1],
                  cg.rng_growth.s[2], cg.rng_growth.s[3], same ? "equal" : "DIFFERENT");
      CHECK(same);
      if (k.seed != 0x0003CE68u) continue;
      // probe 65b's EditData at MLSetup_TransferSteps_Run entry (after FUN_1412E2F50): every record's growth word, by player id
      std::ifstream ft(std::string(priv) + "/probe65/out/edit65b_ts.bin", std::ios::binary);
      const std::vector<uint8_t> et((std::istreambuf_iterator<char>(ft)), {});
      if (et.empty()) { std::printf("probe 65b dump missing: growth check skipped\n"); continue; }
      const ml::World tw = platform::load_ml_world(et);
      std::map<uint32_t, uint32_t> want;
      for (const auto& p : tw.players) want[p.id30] = p.growth;
      size_t n = 0, eq = 0;
      for (const auto& p : cg.world.players)
        if (const auto it = want.find(p.id30); p.id30 && it != want.end()) { ++n; eq += it->second == p.growth; }
      std::printf("growth words vs probe 65b (TransferSteps entry): %zu of %zu equal\n", eq, n);
      CHECK(n == tw.players.size() && eq == n);
      // C1 (b10/notes.md "session 84"): the user training table after FUN_1412E2F50: slot keys, accumulators, +0x103/+0x104 and weights
      // and the kind (training_default_kind) exact
      auto table_check = [](const char* what, const std::vector<ml::World::TrainingEntry>& got, const std::vector<ml::World::TrainingEntry>& want) {
        size_t keys = 0, occupied = 0, fields = 0, kinds = 0;
        for (size_t i = 0; i < want.size() && i < got.size(); ++i) {
          keys += got[i].ref == want[i].ref;
          if ((want[i].ref >> 32) == 0) continue;
          ++occupied;
          fields += got[i].acc == want[i].acc && got[i].weights == want[i].weights && got[i].b103 == want[i].b103 && got[i].b104 == want[i].b104 &&
                    got[i].style == want[i].style && got[i].style_progress == want[i].style_progress &&
                    got[i].style_progress0 == want[i].style_progress0;
          kinds += got[i].kind == want[i].kind;
        }
        std::printf("training table vs probe 65b %s: %zu of %zu keys equal; %zu occupied, %zu with equal accumulators/weights/+0x103/+0x104/+0x158/+0x15C/+0x160, "
                    "%zu equal kinds\n", what, keys, want.size(), occupied, fields, kinds);
        CHECK(got.size() == want.size() && keys == want.size() && fields == occupied && kinds == occupied);
      };
      table_check("(TransferSteps entry)", cg.training_growth, tw.training);
      // MLSetup_TransferSteps_Run's scouting pass: the generator against probe 65b's log after FUN_140F31E50 (run65b.log boundary 34), and
      // the listing bits and squad mixes against the emulated game's EditData at TransferSteps' end (spec_transfersteps.py, scout_test).
      const bool after = cg.rng.s == std::array<uint32_t, 4>{0x9767AA4Cu, 0x52074700u, 0x5A877F54u, 0x8C19BA6Eu};
      std::printf("generator after FUN_140F31E50, seed %08x: %08x %08x %08x %08x %s\n", k.seed, cg.rng.s[0], cg.rng.s[1], cg.rng.s[2],
                  cg.rng.s[3], after ? "equal" : "DIFFERENT");
      CHECK(after);
      std::ifstream fo(std::string(priv) + "/probe65/out/emu65b_ts_out.bin", std::ios::binary);
      const std::vector<uint8_t> eo((std::istreambuf_iterator<char>(fo)), {});
      if (eo.empty()) { std::printf("probe 65b emulated TransferSteps end missing: listing check skipped\n"); continue; }
      const ml::World ow = platform::load_ml_world(eo);
      std::map<uint32_t, uint32_t> listed;
      for (const auto& p : ow.players) if (p.id30) listed[p.id30] = (p.f14a & 6);
      size_t ln = 0, leq = 0;
      for (const auto& p : cg.world.players)
        if (const auto it = listed.find(p.id30); p.id30 && it != listed.end()) { ++ln; leq += it->second == ((p.f14a & 6)); }
      std::printf("listing bits (+0x148 bits 17, 18) vs the emulated game: %zu of %zu equal\n", leq, ln);
      CHECK(ln == listed.size() && leq == ln);
      std::map<uint32_t, const ml::Team*> oteam;
      for (const auto& t : ow.teams) oteam[t.handle] = &t;
      size_t tn = 0, teq = 0;
      for (const auto& t : cg.world.teams)
        if (const auto it = oteam.find(t.handle); it != oteam.end() && scout::agent_club(t)) {
          ++tn;
          teq += t.mix_region == it->second->mix_region && t.mix_region_share == it->second->mix_region_share &&
                 t.mix_age_share == it->second->mix_age_share;
        }
      std::printf("squad mixes vs the emulated game: %zu of %zu equal\n", teq, tn);
      CHECK(tn == 555 && teq == tn);
      // The creation job after MLSetup_Run (FUN_1412F2EA0), with the career's coach (probe 65b: EditData +0x17B54D4 = player 136021):
      // the generator against the S0 probe 65b logged at BuildSeason entry (probe 65c attributes the 6 draws: Below(21) in Finance_InitClub,
      // 5 Next in the coach shuffle), and the season figures against the BuildSeason-entry dump.
      const auto cs = platform::construct_world(v, exe, 101, k.seed, ref, {136021});
      const bool s0 = cs.rng_s0.s == std::array<uint32_t, 4>{0x2FCD83ADu, 0x6E4686F0u, 0x7A77A25Fu, 0xBD26F325u};
      std::printf("generator after the creation job, seed %08x: %08x %08x %08x %08x %s (coaches shuffled %zu)\n", k.seed, cs.rng_s0.s[0],
                  cs.rng_s0.s[1], cs.rng_s0.s[2], cs.rng_s0.s[3], s0 ? "equal to S0" : "DIFFERENT from S0", cs.creation_job.shuffled);
      CHECK(s0 && cs.s0);
      std::ifstream fb(std::string(priv) + "/probe65/out/edit65b_bs.bin", std::ios::binary);
      const std::vector<uint8_t> eb((std::istreambuf_iterator<char>(fb)), {});
      if (!eb.empty()) {
        const ml::World bw = platform::load_ml_world(eb);
        std::printf("season figures vs probe 65b BuildSeason entry: a %d / %d, b %d / %d\n", cs.creation_job.season_a, bw.finance.season_a,
                    cs.creation_job.season_b, bw.finance.season_b);
        CHECK(cs.creation_job.season_a == bw.finance.season_a);
        CHECK(cs.creation_job.season_b == bw.finance.season_b);
        // the job's finance writes in the World: fan count, ranking entry, season figures
        const auto& f = cs.world.finance;
        const auto& g = bw.finance;
        std::printf("finance vs probe 65b BuildSeason entry: fans %u / %u, rank %d %d %d / %d %d %d\n", f.fans, g.fans, f.has_rank, f.rank_byte,
                    f.rank_pos, g.has_rank, g.rank_byte, g.rank_pos);
        CHECK(f.fans == g.fans && f.has_rank == g.has_rank && f.rank_byte == g.rank_byte && f.rank_pos == g.rank_pos);
        CHECK(f.season_a == g.season_a && f.season_b == g.season_b);
        // C2: after the loan returns' leave and join handlers (training_remove / training_init)
        table_check("(BuildSeason entry)", cs.world.training, bw.training);
      }
    }
  }
  // K6 in the constructor: with the career's coach (a creation setting, EditData +0x17B54D4's id) construct_world reproduces S0 and runs
  // BuildSeason; probe 52's creation boundary is after BuildSeason's return, so the built fields must equal the dump.
  {
    const uint32_t coach = uint32_t(e[0x17B54D8] | e[0x17B54D9] << 8 | e[0x17B54DA] << 16 | uint32_t(e[0x17B54DB]) << 24);
    const auto cb = platform::construct_world(v, exe, 101, kSeed52, ref, {coach, e[0x1789487], e[0x1789466] != 0});  // the budget level setting
    CHECK(cb.ok() && cb.s0);
    size_t built = 0;
    for (const auto& s : ml::compare_worlds(ref, cb.world, cb.stand_ins()).fields) {
      const bool out = s.field.rfind("match.", 0) == 0 || s.field == "calendar.day_matches" || s.field.rfind("competition.", 0) == 0 ||
                       s.field.rfind("finance.", 0) == 0;
      if (!out || s.field == "competition.next_entrants") continue;
      ++built;
      std::printf("probe 52 built by the constructor (coach %u): %-24s %6zu of %6zu equal\n", coach, s.field.c_str(), s.equal, s.compared);
      // day rows 0 to 364: row 365 is not a day, it overlaps calendar state BuildSeason leaves to K8 (season_creation_test, FINDINGS)
      if (s.field == "calendar.day_matches") CHECK(s.only_ref == 0 && s.only_got == 0 && s.equal + 1 >= s.compared);
      else CHECK(s.same());
    }
    CHECK(built > 10);
  }
  // ML General Settings (settings audit, session 131): the defaults (the reset 0x1414D64D0: transfer frequency 2, negotiation 2,
  // first window enabled) equal probe 52's creation values; given values reach the World; a level outside 0..4 is refused.
  {
    CHECK(e[0x1789485] == 2 && e[0x1789486] == 2 && e[0x1789488] == 1 && e[0x1789480] == 0);
    for (const char* n : {"settings.transfer_frequency", "settings.negotiation", "settings.first_window", "settings.stops"}) {
      const auto* s = field(ml::compare_worlds(ref, c.world, c.stand_ins()), n);
      CHECK(s && s->compared == 1 && s->same());
      CHECK(c.provenance.at(n) == platform::Source::Derived);
    }
    // The options a running career uses (user decision 2026-12-23): a new career has the scouts' block, a memory dump has not; without a user
    // club nothing of the user's runs.
    const ml::MlOptions on = ml::career_options(platform::construct_world(v, exe, 101, kSeed52, ml::World{}, {136021, 2, true}).world);
    CHECK(on.scout_day && on.player_event_step && on.player_event_offers && on.user_renewals && on.agent_transfers);
    ml::World other = ref;
    CHECK(other.user_team() && !other.scout);
    const ml::MlOptions dump = ml::career_options(other);
    CHECK(!dump.scout_day && dump.player_event_step && dump.player_event_offers && dump.agent_transfers);
    for (ml::Team& x : other.teams) x.user = false;
    const ml::MlOptions none = ml::career_options(other);
    CHECK(!none.scout_day && !none.player_event_step && !none.player_event_offers);
    platform::CareerSettings set;
    set.transfer_frequency = 4;
    set.negotiation = 0;
    set.first_window = false;
    set.stops = 5;
    const auto cn = platform::construct_world(v, exe, 101, kSeed52, ref, set);
    CHECK(cn.ok() && cn.world.agents.difficulty == 4 && cn.world.renewal_setting == 0 && !cn.world.contract_gate && cn.world.transfer_stops == 5);
    set.negotiation = 5;
    CHECK(!platform::construct_world(v, exe, 101, kSeed52, ref, set).ok());
    set.negotiation = 2;
    set.stops = 7;  // not a menu value
    CHECK(!platform::construct_world(v, exe, 101, kSeed52, ref, set).ok());
  }
  // Perturbation 1: a constructed field (player.age) changed in the base must not reach the constructed World.
  {
    ml::World base = ref;
    base.players[0].age += 7;
    const auto c2 = platform::construct_world(v, exe, 101, kSeed52, base);
    CHECK(c2.world.players[0].age == c.world.players[0].age);
    CHECK(c2.provenance.at("player.age") == platform::Source::Files);
    const auto* s = field(ml::compare_worlds(base, c2.world, c2.stand_ins()), "player.age");
    CHECK(s && s->compared - s->equal == 1);  // the diff reports exactly the perturbed player
  }
  // Perturbation 2: a dump-sourced field (match.date) changed in the base is taken over and stays declared as dump.
  {
    ml::World base = ref;
    CHECK(!base.matches.empty());
    if (!base.matches.empty()) base.matches[0].date += 1u << 24;
    const auto c3 = platform::construct_world(v, exe, 101, kSeed52, base);
    CHECK(!c3.world.matches.empty() && c3.world.matches[0].date == base.matches[0].date);
    CHECK(c3.provenance.at("match.date") == platform::Source::Dump && c3.pending.at("match.date") == "K6");
    const auto* s = field(ml::compare_worlds(ref, c3.world, c3.stand_ins()), "match.date");
    CHECK(s && s->compared - s->equal == 1);  // against the unperturbed reference: one differing record
  }
  // Perturbation 3: a constructed field changed after construction is reported as a difference of that field.
  {
    ml::World got = c.world;
    got.teams[0].stadium += 1;
    const auto* s = field(ml::compare_worlds(ref, got, c.stand_ins()), "team.stadium");
    const auto* s0 = field(d, "team.stadium");
    CHECK(s && s0 && s->equal + 1 == s0->equal);
  }
  std::printf(fails ? "FAILED\n" : "construct_world ok\n");
  return fails ? 1 : 0;
}
