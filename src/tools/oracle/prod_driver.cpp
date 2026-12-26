// Research driver: runs production functions (src/game) on a state loaded from an EditData dump through the production adapter
// (src/platform/pc/editdata.cpp), and prints results in the line format the oracle specs compare against. Nothing in src/ links this.
//
//   oracle_prod fields   <edit.bin>                     every player: index, then Player_GetField ids 0x00..0x30 as the adapter decodes them
//   oracle_prod roundtrip <edit.bin>                    K7 adapter check: decode then encode the player records; prints the differing bytes
//   oracle_prod remap    <edit.bin> <env.txt> <out.bin>  research/k7 remap_contracts; writes the resulting EditData, prints "rng s0 s1 s2 s3"
//   oracle_prod normalize <edit.bin> <env.txt> <drop> <out.bin>  research/k7 normalize_loan_ends
//   oracle_prod kinds    <exe>                          the team kinds whose lineups the setup rebuilds (exe_tables read_lineup_rebuild_kinds)
//   oracle_prod strength <edit.bin> <exe> <handle>...   per team handle: the production club strength (club_ranking.h club_strength over
//                                                       team/rating.h player_rating + min(field 0x30, 7) of each roster player)
//   oracle_prod ranking  <edit.bin> [user handle]       the club ranking's rebuild and its inputs: C reg complete; T reg handle:position...;
//                                                       P reg handle:place... (complete regulations, live list); Q code handle place (user);
//                                                       U user points; R handle base current bonus tier (the rebuilt table)
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <vector>

#include <map>
#include <memory>
#include <set>
#include <sstream>

#include "competition/club_ranking.h"
#include "contract_remap.h"
#include "formats/pesdb/pesdb.h"
#include "match/match_day.h"
#include "ml/awards.h"
#include "ml/coaches.h"
#include "ml/players_of_year.h"
#include "ml/popularity_awards.h"
#include "ml/ml_day.h"
#include "ml/ml_day_internal.h"
#include "ml/national_knockouts.h"
#include "ml/messages.h"
#include "ml/objectives_cycle.h"
#include "ml/season_build.h"
#include "ml/user_tracker.h"
#include "ml/user_training.h"
#include "scout/scout_step.h"
#include "ml/season_detail.h"
#include "ml/calendar.h"
#include "ml/club_rank_day.h"
#include "ml/standings_world.h"
#include "ml/career_values.h"
#include "ml/date.h"
#include "ml/regulation_queries.h"
#include "ml/squad_meter.h"
#include "ml/dev_phase.h"
#include "ml/dev_pass.h"
#include "ml/player_event.h"
#include "remap_queries.h"
#include "vfs/vfs.h"
#include "record_io.h"
#include "ml/career_contracts.h"
#include "ml/career_population.h"
#include "pc/career_files.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/rating.h"

namespace {

std::vector<uint8_t> read_file(const char* path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) { std::fprintf(stderr, "cannot read %s\n", path); std::exit(2); }
  return {std::istreambuf_iterator<char>(f), {}};
}

int fields(const char* edit) {
  const auto e = read_file(edit);
  const auto players = pes::platform::load_dev_players(e);
  for (size_t i = 0; i < players.size(); ++i) {
    if (!players[i].present) continue;
    std::printf("%zu", i);
    for (int k = 0; k <= 0x30; ++k) std::printf(" %d", players[i].f[size_t(k)]);
    std::printf("\n");
  }
  return 0;
}

int ranking(const char* edit, const char* user) {
  using namespace pes::ml;
  auto w = pes::platform::load_ml_world(read_file(edit));
  if (user) {
    const uint32_t h = uint32_t(std::strtoul(user, nullptr, 0));
    for (Team& t : w.teams) t.user = t.handle == h;
  }
  for (const auto& [reg, n] : w.regs) {
    if (reg == -1) continue;
    const bool done = regulation_complete(w, reg);
    std::printf("C %d %d\nT %d", reg, int(done), reg);
    for (const auto& r : standings_table(w, reg)) std::printf(" %u:%d", r.team, r.position);
    std::printf("\n");
    if (const auto l = w.reg_teams.find(reg); done && l != w.reg_teams.end()) {
      std::printf("P %d", reg);
      for (uint32_t h : l->second) std::printf(" %u:%d", h, competition_place(w, reg, h));
      std::printf("\n");
    }
  }
  if (const Team* u = w.user_team()) {
    std::set<int> codes;
    for (const auto& [reg, r] : w.reg_words) codes.insert(r.kind);
    for (int c : codes) std::printf("Q %d %u %d\n", c, u->handle, competition_place_by_code(w, c, u->handle));
    std::printf("U %u\n", user_club_points(w));
  }
  rebuild_club_ranking(w);
  for (size_t i = 0; i < w.club_ranking.size(); ++i) {
    const auto& p = w.club_rank_points[i];
    std::printf("R %u %d %d %d %d\n", w.club_ranking[i], p.base, p.current, p.bonus, w.club_rank_byte.at(w.club_ranking[i]));
  }
  return 0;
}

// oracle_prod boost <exe> <edit.bin> <match record> <generator words, four>: ml::detail::boost_user_club on the World loaded from the dump, dated the
// dump's date -> the generator words after it, then "roster index, condition level" per squad player.
int boost(char** a) {
  using namespace pes::ml;
  auto t = pes::platform::read_ml_tables(a[0]);
  t.competitions.derbies = pes::platform::read_derbies((std::filesystem::path(a[0]).parent_path() / "Data").string());
  auto w = pes::platform::load_ml_world(read_file(a[1]));
  const Team* u = w.user_team();
  const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const Match& x) { return int(x.record) == std::atoi(a[2]); });
  if (!u || m == w.matches.end()) { std::fprintf(stderr, "no user club or match\n"); return 2; }
  pes::competition::Xorshift128 rng;
  for (int k = 0; k < 4; ++k) rng.s[size_t(k)] = uint32_t(std::strtoul(a[3 + k], nullptr, 0));
  std::pair<int, bool> r{-2, false};
  if (detail::boost_regulation_allowed(w, m->reg)) r = detail::boost_user_club(w, t, u->handle, *m, w.date, rng);
  std::printf("N %d %d\nG %u %u %u %u\n", r.first, int(r.second), rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
  for (uint32_t idx : u->roster) std::printf("L %u %d\n", idx, w.players[idx].cond);
  return 0;
}

// The owner objectives' conditions on edited states, driven by lines on stdin:
//   load <edit> | patch <offset> <hex bytes> | clubs | prizes | treble | matches <handle> | run <record> <regulation> <leg> <round> | quit
// `patch` changes the loaded capture (it lasts), `run` builds the World from it and evaluates every id's Judge once and its Request at the
// counters 0 to 5. Output: J <id> <fires> <team> <squad ref> <reg> <news> <reset36> <counter>, Q <id> <counter in> <achieved> <failed> <reg>
// <counter out> <unsupported>, `J <id> -` / `Q <id> -` for a class that is not ported, then `end`.
int objectives(const char* exe) {
  using namespace pes::ml;
  auto t = pes::platform::read_ml_tables(exe);
  t.competitions.derbies = pes::platform::read_derbies((std::filesystem::path(exe).parent_path() / "Data").string());
  std::vector<uint8_t> edit;
  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string cmd;
    in >> cmd;
    if (cmd == "quit") break;
    if (cmd == "load") {
      std::string path;
      in >> path;
      edit = read_file(path.c_str());
    } else if (cmd == "patch") {
      size_t at = 0;
      std::string hex;
      in >> std::hex >> at >> hex;
      for (size_t i = 0; i + 1 < hex.size(); i += 2) edit.at(at + i / 2) = uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16));
      continue;
    } else if (cmd == "clubs") {
      const World w = pes::platform::load_ml_world(edit);
      for (const auto& [id, r] : w.reg_words)
        if (is_first_league_period(period_of(r)))
          for (uint32_t h : w.reg_teams.at(id)) {
            const Team* tm = w.team_of(h);
            std::printf("C %u %d %d %u %d %d\n", h, id, period_of(r), r.w304 >> 30, area_of(r), tm ? team_rating_value(w, t.development, *tm) : -1);
          }
    } else if (cmd == "matches") {
      uint32_t h = 0;
      in >> h;
      const World w = pes::platform::load_ml_world(edit);
      for (const Match& m : w.matches)
        if (m.home == h || m.away == h) std::printf("M %u %d %d %d %u %d\n", m.record, m.reg, m.round, m.rules.leg, m.date, int(m.played || m.recorded));
    } else if (cmd == "prizes") {  // P <reg> <stage> <prize> per ended competition of the user club, then L <reg> <play-off 9> <play-off 10> per regulation
      const World w = pes::platform::load_ml_world(edit);
      for (int reg : finished_user_competitions(w)) {
        const auto& r = w.reg_words.at(reg);
        const auto* row = t.competitions.kickoff.find(reg);
        const int stage = competition_place(w, reg, w.user_team()->handle);
        std::printf("P %d %d %d\n", reg, stage, row ? prize_for_stage(row->prizes, r.type, r.w304, r.w308, stage) : 0);
      }
      for (const auto& [id, n] : w.regs) std::printf("L %d %d %d\n", id, linked_playoff(w, t.competitions, id, 9), linked_playoff(w, t.competitions, id, 10));
    } else if (cmd == "treble") {  // T <message id, 0: none> <noted>: the once-a-season message of a club that has won everything (ml::messages_outer_day)
      World w = pes::platform::load_ml_world(edit);
      messages_outer_day(w, t.competitions, true);
      uint32_t id = 0;
      for (const auto& m : w.messages) if (m.id == msg::kTreble || m.id == msg::kTrebleBothHalves) id = m.id;
      std::printf("T %u %d\n", id, int(w.treble_noted));
    } else if (cmd == "run") {
      ObjectiveMatch b;
      in >> std::dec >> b.id >> b.reg >> b.state >> b.round;
      b.present = b.id != 0xFFFF && b.reg != 0xFFFF;
      const World w = pes::platform::load_ml_world(edit);
      const Team* u = detail::club_job_team(w);
      const ObjectiveContext c{w, t, b, w.date, u ? u->handle : 0xFFFFFFFFu};
      const ObjectiveClasses& cl = objective_classes();
      for (size_t id = 0; id < cl.judge.size(); ++id) {
        if (cl.judge[id].name) {
          JudgeResult r;
          if (!cl.judge[id].judge) std::printf("J %zu -\n", id);
          else {
            cl.judge[id].judge(c, r);
            std::printf("J %zu %d %u %llu %u %u %d %u %d\n", id, int(r.fires), r.team, static_cast<unsigned long long>(r.squad_ref), r.reg, r.news_param, int(r.reset36), r.counter, int(r.unsupported));
          }
        }
        if (!cl.request[id].name) continue;
        if (!cl.request[id].request) { std::printf("Q %zu -\n", id); continue; }
        for (uint32_t k = 0; k < 6; ++k) {
          RequestResult r;
          uint32_t n = k;
          cl.request[id].request(c, r, n);
          std::printf("Q %zu %u %d %d %u %u %d\n", id, k, int(r.achieved), int(r.failed), r.reg, n, int(r.unsupported));
        }
      }
    }
    std::printf("end\n");
    std::fflush(stdout);
  }
  return 0;
}

int strength(const char* edit, const char* exe, int n, char** handles) {
  const auto e = read_file(edit);
  const auto tables = pes::platform::read_rating_tables(exe);
  if (!tables.complete()) { std::fprintf(stderr, "rating tables unreadable\n"); return 2; }
  const auto w = pes::platform::load_ml_world(e);
  for (int i = 0; i < n; ++i) {
    const uint32_t h = uint32_t(std::strtoul(handles[i], nullptr, 0));
    const pes::ml::Team* team = nullptr;
    for (const auto& t : w.teams) if (t.handle == h) { team = &t; break; }
    if (!team) { std::printf("%#x missing\n", h); continue; }
    std::vector<uint8_t> values;
    for (uint32_t idx : team->roster) {
      std::array<int32_t, pes::team::kGetters> g{};
      std::copy_n(w.dev[idx].f.begin(), g.size(), g.begin());
      values.push_back(uint8_t(uint8_t(pes::team::player_rating(g, tables)) + std::min<int32_t>(w.dev[idx].f[0x30], 7)));
    }
    std::printf("%#x %u\n", h, pes::competition::club_strength(values));
  }
  return 0;
}

// Model Team_AutoSelectLineup (mode 3) per CPU team of a dump, through ml::sim_team as run_day builds it: <handle hex> <11 roster indices>.
int autolineup(const char* edit, const char* exe) {
  const auto e = read_file(edit);
  const auto tables = pes::platform::read_rating_tables(exe);
  if (!tables.complete()) { std::fprintf(stderr, "rating tables unreadable\n"); return 2; }
  const auto w = pes::platform::load_ml_world(e);
  for (const auto& t : w.teams) {
    if (t.user || t.roster.size() < 11) continue;
    std::printf("%x", t.handle);
    for (int k : pes::match::auto_lineup(pes::ml::sim_team(w, t), tables)) std::printf(" %d", k);
    std::printf("\n");
  }
  return 0;
}

// The model's squads for one match record of a dump from a given generator state (probe 67: a user-club quick sim): the final XI of
// both sides (substitutes in their slots) as player record indices, home then away, for comparison with MatchSim_BuildSquads emulated.
int usersim(const char* edit, const char* exe, uint32_t record, const uint32_t* s) {
  const auto e = read_file(edit);
  const auto tables = pes::platform::read_rating_tables(exe);
  if (!tables.complete()) { std::fprintf(stderr, "rating tables unreadable\n"); return 2; }
  auto w = pes::platform::load_ml_world(e);
  if (const char* u = std::getenv("UNAVAIL"))  // comma-separated record indices made unavailable (+0x148 != 0), as the oracle spec does
    for (std::istringstream in(u); in.good();) { std::string t; std::getline(in, t, ','); if (!t.empty()) w.players[std::stoul(t)].days_out = 1; }
  for (const auto& m : w.matches) {
    if (m.record != record) continue;
    const auto* h = w.team_of(m.home);
    const auto* a = w.team_of(m.away);
    if (!h || !a) { std::fprintf(stderr, "side not found\n"); return 2; }
    pes::competition::Xorshift128 rng;
    rng.s = {s[0], s[1], s[2], s[3]};
    auto sh = pes::ml::sim_team(w, *h), sa = pes::ml::sim_team(w, *a);
    sh.user_match = sh.cpu && a->user;
    sa.user_match = sa.cpu && h->user;
    const auto out = pes::match::sim_cpu_match(sh, sa, m.rules, tables, rng);
    for (const auto& [t, xi] : {std::pair{h, &out.xi_home}, std::pair{a, &out.xi_away}}) {
      std::printf("%x", t->handle);
      for (int k : *xi) std::printf(" %u", t->roster[size_t(k)]);
      std::printf("\n");
    }
    std::printf("start home");
    for (int k : out.start_home) std::printf(" %d", k);
    std::printf("\nstart away");
    for (int k : out.start_away) std::printf(" %d", k);
    std::printf("\n");
    return 0;
  }
  std::fprintf(stderr, "record %u not found\n", record);
  return 2;
}

// The dependency answers for the K7 port (written by spec_contract_remap.py from the game's own functions under emulation):
//   global <season_start> <setting> <user_ref> <game_kind> <invalid_ref> <invalid_team> | rng <s0..s3> | event <type> <date>
//   team <handle> <confederation> <league regulation> | calendar <regulation> <type> | wage <ref> <team> <value>      (all hex)
struct EnvFile {
  pes::research::k7::RemapEnv env;
  pes::competition::Xorshift128 rng;
  std::map<uint32_t, std::pair<uint32_t, int>> team;
  std::map<int, int> calendar;
  std::map<int, uint32_t> event;
  std::map<std::pair<uint64_t, uint32_t>, int32_t> wage;
};

uint64_t hex(std::istringstream& in) { std::string t; in >> t; return std::stoull(t, nullptr, 16); }

void missing(const char* what, uint64_t key) { std::fprintf(stderr, "env has no %s for %#llx\n", what, (unsigned long long)key); std::exit(3); }

std::unique_ptr<EnvFile> read_env(const char* path) {
  auto f = std::make_unique<EnvFile>();
  std::ifstream in(path);
  std::string line;
  while (std::getline(in, line)) {
    std::istringstream l(line);
    std::string tag;
    l >> tag;
    if (tag == "global") {
      f->env.season_start = uint32_t(hex(l)); f->env.setup_setting = int(hex(l)); f->env.user_ref = hex(l);
      f->env.game_kind = int(hex(l)); f->env.invalid_ref = hex(l); f->env.invalid_team = uint32_t(hex(l));
    } else if (tag == "rng") {
      for (auto& w : f->rng.s) w = uint32_t(hex(l));
    } else if (tag == "event") {
      const int t = int(hex(l)); f->event[t] = uint32_t(hex(l));
    } else if (tag == "team") {
      const uint32_t h = uint32_t(hex(l)); const uint32_t c = uint32_t(hex(l)); f->team[h] = {c, int(int16_t(hex(l)))};
    } else if (tag == "calendar") {
      const int r = int(int16_t(hex(l))); f->calendar[r] = int(hex(l));
    } else if (tag == "wage") {
      const uint64_t r = hex(l); const uint32_t t = uint32_t(hex(l)); f->wage[{r, t}] = int32_t(uint32_t(hex(l)));
    }
  }
  EnvFile* e = f.get();
  e->env.wage = [e](uint64_t r, uint32_t t) { auto it = e->wage.find({r, t}); if (it == e->wage.end()) missing("wage", r); return it->second; };
  e->env.confederation = [e](uint32_t t) { auto it = e->team.find(t); if (it == e->team.end()) missing("team", t); return it->second.first; };
  e->env.league_regulation = [e](uint32_t t) { auto it = e->team.find(t); if (it == e->team.end()) missing("team", t); return it->second.second; };
  e->env.calendar_type = [e](int r) { auto it = e->calendar.find(r); if (it == e->calendar.end()) missing("calendar", uint64_t(r)); return it->second; };
  e->env.event_date = [e](int t) { auto it = e->event.find(t); if (it == e->event.end()) missing("event", uint64_t(t)); return it->second; };
  return f;
}

void write_file(const char* path, const std::vector<uint8_t>& b) {
  std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(b.data()), std::streamsize(b.size()));
}

int roundtrip(const char* edit) {
  const auto e = read_file(edit);
  auto out = e;
  pes::research::k7::encode_records(pes::research::k7::decode_records(e), out);
  size_t diff = 0;
  for (size_t i = 0; i < e.size(); ++i) diff += e[i] != out[i];
  std::printf("roundtrip differing bytes %zu\n", diff);
  return diff != 0;
}

// K7 dependency check: each answer the game's dependency functions gave under emulation (env file) against the typed candidates in
// research/k7/remap_queries.h and the production functions on the production World loaded from the same dump (load_ml_world).
// The country groups come from the dump's country table (+0x1843F20, 0x4C each, count +0x184B5E0: id = +0x48 & 0x1FF, group = +0x48
// bits 22-24) and are checked against Country.bin byte 4 (region).
int deps(const char* edit, const char* envp, const char* exe, const char* data) {
  const auto e = read_file(edit);
  const auto env = read_env(envp);
  const auto w = pes::platform::load_ml_world(e);
  const auto tables = pes::platform::read_ml_tables(exe);
  const auto rating = pes::platform::read_rating_tables(exe);
  auto u32 = [&](size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
  std::map<int, int> country_group;
  for (size_t k = 0, n = u32(0x184B5E0); k < n; ++k) {
    const uint32_t v = u32(0x1843F20 + 0x4C * k + 0x48);
    country_group.emplace(int(v & 0x1FF), int(v >> 22 & 7));
  }
  {  // the same values from the installed Country.bin
    pes::vfs::Vfs vfs;
    vfs.mount_game(data);
    const auto cb = vfs.read("common/etc/pesdb/Country.bin");
    size_t same = 0, n = 0;
    for (const auto& c : pes::pesdb::parse_countries(cb.data(), cb.size())) {
      const auto it = country_group.find(c.id);
      ++n;
      if (it != country_group.end() && it->second == c.region) ++same;
      else std::printf("country %u: dump group %d, Country.bin region %u\n", c.id, it == country_group.end() ? -1 : it->second, c.region);
    }
    std::printf("country group vs Country.bin byte 4: %zu of %zu equal (dump table %zu records)\n", same, n, country_group.size());
    // The remap's input contract (+0x138 at its entry) against Player.bin's contract end (decimal YYYYMMDD, 0 = none -> Date_Invalid).
    const auto pb = vfs.read("common/etc/pesdb/Player.bin");
    std::map<uint32_t, uint32_t> file_contract;
    for (const auto& p : pes::pesdb::parse_players(pb.data(), pb.size())) {
      const uint32_t c = p.contract_end;
      file_contract[p.id] = c == 0 ? 0x0000FFFFu : (c / 10000) | (c / 100 % 100) << 16 | (c % 100) << 24;
    }
    size_t c_ok = 0, c_n = 0, c_shown = 0;
    for (size_t i = 0; i < w.players.size(); ++i) {
      const auto it = file_contract.find(w.players[i].id30);
      if (it == file_contract.end()) continue;
      ++c_n;
      const uint32_t got = u32(i * 0x17C + 0x138);
      if (got == it->second) ++c_ok;
      else if (++c_shown <= 5) std::printf("contract %zu id %u: remap input %#x, Player.bin %#x\n", i, w.players[i].id30, got, it->second);
    }
    std::printf("remap input contract vs Player.bin: %zu of %zu equal\n", c_ok, c_n);
  }
  // events
  size_t ev_ok = 0;
  for (const auto& [t, d] : env->event) {
    const std::optional<uint32_t> got = pes::ml::calendar_event_date(w, t);
    const bool ok = got && *got == d;
    ev_ok += ok;
    if (!ok) std::printf("event %#x: game %#x, calendar_event_date %#x\n", t, d, got ? *got : 0u);
  }
  std::printf("event dates: %zu of %zu equal\n", ev_ok, env->event.size());
  // teams
  size_t reg_ok = 0, conf_ok = 0;
  for (const auto& [h, cr] : env->team) {
    const int reg = h == 0xFFFFFFFFu ? -1 : pes::ml::first_league_regulation(w, h);
    const int conf = h == 0xFFFFFFFFu ? 6 : pes::research::k7::team_confederation(w, country_group, h);
    const bool rok = int16_t(reg) == int16_t(cr.second), cok = uint32_t(conf) == cr.first;
    reg_ok += rok;
    conf_ok += cok;
    if (!rok || !cok) std::printf("team %#x: game conf %u reg %d, research conf %d reg %d\n", h, cr.first, cr.second, conf, reg);
  }
  std::printf("league regulation: %zu of %zu equal; confederation: %zu of %zu equal\n", reg_ok, env->team.size(), conf_ok, env->team.size());
  size_t cal_ok = 0;
  for (const auto& [r, c] : env->calendar) {
    const int got = pes::ml::calendar_type(w, tables.competitions, r);
    cal_ok += got == c;
    if (got != c) std::printf("calendar %d: game %d, research %d\n", r, c, got);
  }
  std::printf("calendar type: %zu of %zu equal\n", cal_ok, env->calendar.size());
  // wages: the production wage rule (career_values.h creation_wage over finance.h player_value) on the record's own inputs
  size_t wage_ok = 0, stored = 0, shown = 0;
  for (const auto& [key, v] : env->wage) {
    const auto [ref, team] = key;
    const size_t i = size_t(ref & 0xFFFF);
    const auto& p = w.players[i];
    std::array<int32_t, pes::team::kGetters> g{};
    std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
    pes::ml::WageInput in;
    in.rating = pes::team::player_rating(g, rating);
    in.f13c = p.f13c;
    in.f30 = w.dev[i].f[0x30];
    in.f149 = p.f149;
    if (const auto* t = w.team_of(team); t && t->handle == team) {
      in.team_valid = true;
      const auto rb = w.club_rank_byte.find(team);
      in.rank_byte = rb == w.club_rank_byte.end() ? 0 : rb->second;
      in.tier = t->tier;
    }
    const uint32_t stored_wage = u32(i * 0x17C + 0x170) & 0xFFFFFF;
    stored += int32_t(stored_wage) > 0;
    const int32_t got = pes::ml::creation_wage(stored_wage, in);
    wage_ok += got == v;
    if (got != v && ++shown <= 20) std::printf("wage %zu team %#x: game %d, production %d (stored %u)\n", i, team, v, got, stored_wage);
  }
  std::printf("wage: %zu of %zu equal (%zu with a stored wage)\n", wage_ok, env->wage.size(), stored);
  // Loaned players: does the wage at the owning club (+0x160) differ from the wage at the club the remap asks for (slot 0)?
  size_t loaned = 0, differs = 0;
  for (size_t i = 0; i < w.players.size(); ++i) {
    if (!(u32(i * 0x17C + 0x148) & 0x10000)) continue;
    ++loaned;
    auto rb = [&](uint32_t h) { const auto it = w.club_rank_byte.find(h); return it == w.club_rank_byte.end() ? -1 : it->second; };
    const auto* a = w.team_of(w.players[i].team0);
    const auto* b = w.team_of(w.players[i].loan_owner);
    differs += !a || !b || rb(a->handle) != rb(b->handle) || a->tier != b->tier;
  }
  std::printf("loaned players %zu: owner and slot-0 club differ in rank byte or tier for %zu\n", loaned, differs);
  return 0;
}

// The remap's queries answered by the typed candidates on the production World loaded from `edit` (no emulator answers): the proposed
// production data flow. Globals from the dump (season start +0x178946C, setting +0x1795D20, user ref +0x1819540); generator from argv.
struct TypedEnv {
  pes::ml::World w;
  pes::ml::MlTables tables;
  pes::team::RatingTables rating;
  std::map<int, int> country_group;
  std::vector<uint32_t> stored_wage;
  pes::research::k7::RemapEnv env;
};

std::unique_ptr<TypedEnv> typed_env(const std::vector<uint8_t>& e, const char* exe) {
  auto t = std::make_unique<TypedEnv>();
  auto u32 = [&](size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
  t->w = pes::platform::load_ml_world(e);
  t->tables = pes::platform::read_ml_tables(exe);
  t->development.rating = pes::platform::read_rating_tables(exe);
  for (size_t k = 0, n = u32(0x184B5E0); k < n; ++k) {
    const uint32_t v = u32(0x1843F20 + 0x4C * k + 0x48);
    t->country_group.emplace(int(v & 0x1FF), int(v >> 22 & 7));
  }
  for (size_t i = 0; i < t->w.players.size(); ++i) t->stored_wage.push_back(u32(i * 0x17C + 0x170) & 0xFFFFFF);
  TypedEnv* p = t.get();
  auto& env = t->env;
  env.invalid_ref = 0xFFFF;
  env.invalid_team = 0xFFFFFFFFu;
  env.season_start = u32(0x178946C);
  env.setup_setting = int(u32(0x1795D20));
  env.user_ref = uint64_t(u32(0x1819540)) | uint64_t(u32(0x1819544)) << 32;
  env.game_kind = 9;
  env.wage = [p](uint64_t ref, uint32_t team) {
    const size_t i = size_t(ref & 0xFFFF);
    std::array<int32_t, pes::team::kGetters> g{};
    std::copy_n(p->w.dev[i].f.begin(), g.size(), g.begin());
    pes::ml::WageInput in;
    in.rating = pes::team::player_rating(g, p->rating);
    in.f13c = p->w.players[i].f13c;
    in.f30 = p->w.dev[i].f[0x30];
    in.f149 = p->w.players[i].f149;
    if (const auto* tm = p->w.team_of(team); tm && tm->handle == team) {
      in.team_valid = true;
      const auto rb = p->w.club_rank_byte.find(team);
      in.rank_byte = rb == p->w.club_rank_byte.end() ? 0 : rb->second;
      in.tier = tm->tier;
    }
    return pes::ml::creation_wage(p->stored_wage[i], in);
  };
  env.confederation = [p](uint32_t team) {
    return team == 0xFFFFFFFFu ? 6u : uint32_t(pes::research::k7::team_confederation(p->w, p->country_group, team));
  };
  env.league_regulation = [p](uint32_t team) { return team == 0xFFFFFFFFu ? -1 : pes::ml::first_league_regulation(p->w, team); };
  env.calendar_type = [p](int reg) { return pes::ml::calendar_type(p->w, p->tables.competitions, reg); };
  env.event_date = [p](int type) { return pes::ml::calendar_event_date(p->w, type).value(); };
  return t;
}

// oracle_prod typed <remap|normalize> <edit.bin> <exe> <s0 s1 s2 s3 | drop> <out.bin>
int typed(const std::string& what, const char* edit, const char* exe, char** args, const char* outp) {
  auto e = read_file(edit);
  const auto t = typed_env(e, exe);
  auto recs = pes::research::k7::decode_records(e);
  if (what == "remap") {
    pes::competition::Xorshift128 rng;
    for (int k = 0; k < 4; ++k) rng.s[size_t(k)] = uint32_t(std::stoul(args[k], nullptr, 16));
    pes::research::k7::remap_contracts(recs, t->env, rng);
    std::printf("rng %08x %08x %08x %08x\n", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
  } else {
    pes::research::k7::normalize_loan_ends(recs, t->env, std::string(args[0]) != "0");
  }
  pes::research::k7::encode_records(recs, e);
  write_file(outp, e);
  return 0;
}

// Date_DaysBetween check: one "a b" pair of hex date words per line in, one decimal ml::days_between per line out.
int days(const char* path) {
  std::ifstream in(path);
  std::string a, b;
  while (in >> a >> b)
    std::printf("%d\n", pes::ml::days_between(uint32_t(std::stoul(a, nullptr, 16)), uint32_t(std::stoul(b, nullptr, 16))));
  return 0;
}

int remap(const char* edit, const char* envp, const char* outp) {
  auto e = read_file(edit);
  auto env = read_env(envp);
  auto recs = pes::research::k7::decode_records(e);
  pes::research::k7::remap_contracts(recs, env->env, env->rng);
  pes::research::k7::encode_records(recs, e);
  write_file(outp, e);
  std::printf("rng %08x %08x %08x %08x\n", env->rng.s[0], env->rng.s[1], env->rng.s[2], env->rng.s[3]);
  return 0;
}

int normalize(const char* edit, const char* envp, bool drop, const char* outp) {
  auto e = read_file(edit);
  auto env = read_env(envp);
  auto recs = pes::research::k7::decode_records(e);
  pes::research::k7::normalize_loan_ends(recs, env->env, drop);
  pes::research::k7::encode_records(recs, e);
  write_file(outp, e);
  return 0;
}

}  // namespace

// oracle_prod seed <data_dir> <edit.bin> <club> [last seed, hex]: the generator's seed word at the contract remap, recovered from a dump taken after the
// setup (its drawn contract years). The draw schedule comes from the constructed World (ml::remap_contracts' order: MLSetup_ContractYears'
// bound by age where the file contract is missing or not after the season start, then MLSetup_FlagPlayer's 100 where the player has a
// contract state and a club); each drawn year the dump holds fixes one draw. Every seed word is tried (the other three words are fixed).
int seed(const char* data, const char* edit, const char* club_s, uint64_t last) {
  pes::vfs::Vfs v;
  v.mount_game(data);
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const auto ref = pes::platform::load_ml_world(read_file(edit));
  const uint32_t club = uint32_t(std::stoul(club_s));
  const auto c = pes::platform::construct_world(v, exe, club, 0, ref);
  const auto clubs = pes::platform::career_clubs(v, exe);
  const auto tf = pes::platform::career_team_files(v, exe, clubs);
  const auto ur = pes::ml::user_region(pes::platform::career_load_regulations(v, exe), club);
  const auto files = pes::platform::career_player_files(v, exe, clubs, tf, {ur.league_region, ur.newface_region});
  const auto& w = c.world;
  if (files.size() != w.players.size() || ref.players.size() != w.players.size()) { std::printf("player tables differ in size\n"); return 1; }
  const auto cs = pes::ml::creation_contract_setup(w, pes::platform::read_ml_tables(exe), w.user_team() ? w.user_team()->handle : 0xFFFFFFFFu, nullptr);
  struct Draw { uint32_t n; int want; };  // want: the value the dump fixes, -1 unknown
  std::vector<Draw> sched;
  auto r0 = pes::ml::creation_generator(0);
  size_t known = 0;
  for (size_t i = 0; i < w.players.size(); ++i) {
    const auto& p = w.players[i];
    const uint32_t f = files[i].contract_end;
    const uint32_t word = pes::ml::date_from_yyyymmdd(f);
    const bool no_contract = (p.w13c & 0xF) - 2u < 2u;
    if (pes::ml::is_invalid_date(word) || !pes::ml::date_before(cs.season_start, word)) {
      const uint32_t n = p.age < 24 ? 2 : p.age < 30 ? 3 : p.age < 35 ? 5 : 2;
      const int base = p.contract_year - int(r0.below(n)) - 1;  // the year the drawn count adds to (seed 0 run)
      const int got = ref.players[i].contract_year;
      const int want = !no_contract && got != 0 && got - base - 1 >= 0 && got - base - 1 < int(n) ? got - base - 1 : -1;
      known += want >= 0;
      sched.push_back({n, want});
    }
    if (!no_contract && p.team0 != 0xFFFFFFFFu) { r0.below(100); sched.push_back({100, -1}); }
  }
  std::printf("schedule: %zu draws, %zu fixed by the dump\n", sched.size(), known);
  for (uint64_t s = 0; s <= last; ++s) {
    auto r = pes::ml::creation_generator(uint32_t(s));
    size_t hit = 0;
    bool ok = true;
    for (const Draw& d : sched) {
      const int x = int(r.below(d.n));
      if (d.want < 0) continue;
      if (x != d.want) { ok = false; break; }
      if (++hit == 40) break;
    }
    if (!ok) continue;
    auto r2 = pes::ml::creation_generator(uint32_t(s));
    size_t eq = 0, n = 0;
    for (const Draw& d : sched) {
      const int x = int(r2.below(d.n));
      if (d.want >= 0) { ++n; eq += x == d.want; }
    }
    std::printf("seed %08x: %zu of %zu fixed draws equal; generator after the remap %08x %08x %08x %08x\n", uint32_t(s), eq, n, r2.s[0], r2.s[1],
                r2.s[2], r2.s[3]);
  }
  return 0;
}

// oracle_prod fieldscan <data_dir> <edit.bin>: Player.bin bit fields (any offset, widths 1-16) equal, for every player, to the dump's record
// +0x14C team id (u32 >> 14; 0 when the word is 0xFFFFFFFF) and to the byte +0x150. Prints the fields that fit all players.
int fieldscan(const char* data, const char* edit) {
  pes::vfs::Vfs v;
  v.mount_game(data);
  const auto pb = v.read("common/etc/pesdb/Player.bin");
  const auto players = pes::pesdb::parse_players(pb.data(), pb.size());
  std::map<uint32_t, const pes::pesdb::Player*> by_id;
  for (const auto& p : players) by_id.emplace(p.id, &p);
  const auto e = read_file(edit);
  auto u32 = [&](size_t o) { return uint32_t(e[o]) | uint32_t(e[o + 1]) << 8 | uint32_t(e[o + 2]) << 16 | uint32_t(e[o + 3]) << 24; };
  struct T { const pes::pesdb::Player* f; uint32_t club, b150; };
  std::vector<T> ts;
  for (size_t i = 0, n = u32(0xD0BCE8); i < n; ++i) {
    const size_t p = i * 0x17C;
    const auto it = by_id.find(u32(p + 0x30));
    if (it == by_id.end()) continue;
    const uint32_t w = u32(p + 0x14C);
    ts.push_back({it->second, w == 0xFFFFFFFFu ? 0u : w >> 14, e[p + 0x150]});
  }
  std::printf("%zu players with a Player.bin record\n", ts.size());
  for (int which = 0; which < 2; ++which)
    for (unsigned wd = 1; wd <= 16; ++wd)
      for (size_t bit = 0; bit + wd <= pes::pesdb::kPlayerSize * 8; ++bit) {
        size_t ok = 0;
        for (const T& t : ts) {
          const uint32_t x = pes::pesdb::bit_field(t.f->raw.data(), t.f->raw.size(), bit, wd);
          if (x != (which ? t.b150 : t.club)) break;
          ++ok;
        }
        if (ok == ts.size()) std::printf("%s = bit %zu width %u\n", which ? "+0x150" : "+0x14C id", bit, wd);
      }
  {  // the low 13 bits of Player.bin +0x00 against the +0x14C id: sample pairs
    std::map<uint32_t, std::map<uint32_t, size_t>> m;
    for (const T& t : ts) ++m[pes::pesdb::bit_field(t.f->raw.data(), t.f->raw.size(), 0, 32)][t.club];
    size_t k = 0;
    for (const auto& [x, ys] : m) {
      if (k++ % 25 != 0) continue;
      std::printf("  +0x00 %08x:", x);
      for (const auto& [y, n] : ys) std::printf(" id %u x%zu", y, n);
      std::printf("\n");
    }
  }
  // Functions of a field: every player with the same field value holds the same target (widths 1-16; distinct values reported).
  for (int which = 0; which < 2; ++which)
    for (unsigned wd = 1; wd <= 16; ++wd)
      for (size_t bit = 0; bit + wd <= pes::pesdb::kPlayerSize * 8; ++bit) {
        std::map<uint32_t, uint32_t> f;
        bool ok = true;
        for (const T& t : ts) {
          const uint32_t x = pes::pesdb::bit_field(t.f->raw.data(), t.f->raw.size(), bit, wd), y = which ? t.b150 : t.club;
          const auto [it, fresh] = f.emplace(x, y);
          if (!fresh && it->second != y) { ok = false; break; }
        }
        if (ok && f.size() > 1) std::printf("%s is a function of bit %zu width %u (%zu values)\n", which ? "+0x150" : "+0x14C id", bit, wd, f.size());
      }
  return 0;
}

// oracle_prod importance <edit.bin> <exe> <pairs.txt>: per line "player_index team_handle_hex" -> "importance_float_bits age_curve_class"
// (production ml::team_importance with the team's formation positions and ml::age_curve_class).
int importance(const char* edit, const char* exe, const char* pairs) {
  const auto w = pes::platform::load_ml_world(read_file(edit));
  const auto t = pes::platform::read_ml_tables(exe);
  std::ifstream in(pairs);
  for (std::string a, b; in >> a >> b;) {
    const uint32_t i = uint32_t(std::stoul(a)), h = uint32_t(std::stoul(b, nullptr, 16));
    const pes::ml::Team* tm = w.team_of(h);
    const float f = tm ? pes::ml::team_importance(w, t.development, i, *tm, tm->pos) : 5.0f;
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    std::printf("%08x %x\n", bits, unsigned(pes::ml::age_curve_class(t.transfers.pe, w.dev[i].f[0], w.players[i].age, w.players[i].age_adj)));
  }
  return 0;
}

// oracle_prod retire <edit.bin> <exe> <europe 0|1> <four state words, hex>: "F <record>" per player the retirement roll flags, "M <record>" per
// retirement message, "S <state words>" after it (production detail::roll_retirement_flags).
int retire(const char* edit, const char* exe, bool europe, char** seed) {
  auto w = pes::platform::load_ml_world(read_file(edit));
  const auto t = pes::platform::read_ml_tables(exe);
  pes::competition::Xorshift128 rng;
  for (size_t k = 0; k < 4; ++k) rng.s[k] = uint32_t(std::stoul(seed[k], nullptr, 16));
  std::vector<uint32_t> before;
  for (const auto& p : w.players) before.push_back(p.w13c);
  pes::ml::detail::roll_retirement_flags(w, t, europe, rng);
  for (size_t i = 0; i < before.size(); ++i) if ((w.players[i].w13c ^ before[i]) >> 26 & 1) std::printf("F %zu\n", i);
  for (const auto& m : w.messages) if (m.id == pes::ml::msg::kRetirement) std::printf("M %u\n", uint32_t(m.a) & 0xFFFF);
  std::printf("S %08x %08x %08x %08x\n", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
  return 0;
}

// oracle_prod devphase <exe> <cases.txt>: per line the six development bytes +0x150..+0x155 as hex -> "next_phase bucket" (production
// ml::next_phase and ml::dev_bucket).
int devphase(const char* exe, const char* cases) {
  const auto t = pes::platform::read_ml_tables(exe);
  std::ifstream in(cases);
  for (std::string h; in >> h;) {
    auto byte = [&](size_t k) { return uint8_t(std::stoul(h.substr(2 * k, 2), nullptr, 16)); };
    pes::ml::DevBytes d;
    d.phase = byte(0);
    for (size_t k = 0; k < 4; ++k) d.pair[k] = int8_t(byte(1 + k));
    d.progress = byte(5);
    std::printf("%d %d\n", pes::ml::next_phase(d, t.development.dev), pes::ml::dev_bucket(d, t.development.dev));
  }
  return 0;
}

// oracle_prod devstep <exe> <cases.txt>: per line the six development bytes +0x150..+0x155 and the bucket (+0x140 >> 30) as hex -> "phase
// bucket" after production ml::phase_after_step (the daily sample's NextPhase(p, 0, 0) and bucket update).
int devstep(const char* exe, const char* cases) {
  const auto t = pes::platform::read_ml_tables(exe);
  std::ifstream in(cases);
  for (std::string h; in >> h;) {
    auto byte = [&](size_t k) { return uint8_t(std::stoul(h.substr(2 * k, 2), nullptr, 16)); };
    pes::team::DevSamplePlayer d;
    d.phase = byte(0);
    for (size_t k = 0; k < 4; ++k) d.pairs[k] = int8_t(byte(1 + k));
    d.progress = byte(5);
    d.bucket = byte(6);
    pes::ml::phase_after_step(d, t.development.dev);
    std::printf("%d %d\n", d.phase, d.bucket);
  }
  return 0;
}

// oracle_prod training <exe> <edit.bin> <cases.txt>: per line "record kind w0 .. w6": the player's entry of the user training table with that kind
// and those weights -> "amount" for every ability id 0..63 (kind 0x1E, the entry's), then the four pair scores after training_cap_pairs and
// after training_apply on the loaded record.
int training(const char* exe, const char* edit, const char* cases) {
  const auto t = pes::platform::read_ml_tables(exe);
  const auto w = pes::platform::load_ml_world(read_file(edit));
  std::ifstream in(cases);
  uint32_t idx;
  int kind;
  while (in >> idx >> kind) {
    const auto* held = pes::ml::find_training_entry(w, idx);
    pes::ml::World::TrainingEntry e = held ? *held : pes::ml::World::TrainingEntry{};
    e.kind = kind;
    for (auto& x : e.weights) { int v; in >> v; x = int8_t(v); }
    for (int a = 0; a < 64; ++a) std::printf("%d ", pes::ml::training_amount(&e, a, 0x1E, false, t.development.training));
    auto d = w.dev[idx];
    pes::ml::training_cap_pairs(d, t.development.dev, t.development.training);
    for (int8_t v : d.pairs) std::printf("%d ", v);
    d = w.dev[idx];
    pes::ml::training_apply(d, held ? &e : nullptr, t.development.dev, t.development.training);
    for (int8_t v : d.pairs) std::printf("%d ", v);
    std::printf("\n");
  }
  return 0;
}

// oracle_prod scenes <exe>: the story scenes' conditions (ml::scene_test) for spec_scenes.py. Commands on standard input:
//   load <edit> | patch <offset> <hex bytes>    as in the objectives mode
//   leagues                                     prints `<club> <regulation>` per club of a league
//   derbies                                     prints `<match record>` per league match between derby rivals
//   record <id> <0x88 bytes, hex>               the scene's record, as the game's runtime block holds it
//   run <match record> <regulation> <leg> <round>  the match block's words; prints per ported scene `<id> <shown> <record, hex> <posted message, hex>...`
// `run` and `load` end with a line `end`.
int scenes(const char* exe) {
  using namespace pes::ml;
  auto t = pes::platform::read_ml_tables(exe);
  t.competitions.derbies = pes::platform::read_derbies((std::filesystem::path(exe).parent_path() / "Data").string());
  std::vector<uint8_t> edit;
  std::vector<SceneRecord> records(kSceneCount);
  const auto bytes_of = [](const std::string& hex) {
    std::vector<uint8_t> b;
    for (size_t i = 0; i + 1 < hex.size(); i += 2) b.push_back(uint8_t(std::stoul(hex.substr(i, 2), nullptr, 16)));
    return b;
  };
  const auto hex_of = [](const std::vector<uint8_t>& b) {
    std::string s;
    char two[3];
    for (uint8_t v : b) { std::snprintf(two, sizeof two, "%02x", v); s += two; }
    return s;
  };
  std::string cmd;
  while (std::cin >> cmd && cmd != "quit") {
    if (cmd == "load") {
      std::string path;
      std::cin >> path;
      edit = read_file(path.c_str());
    } else if (cmd == "patch") {
      size_t at = 0;
      std::string hex;
      std::cin >> std::hex >> at >> std::dec >> hex;
      const auto b = bytes_of(hex);
      std::copy(b.begin(), b.end(), edit.begin() + std::ptrdiff_t(at));
      continue;
    } else if (cmd == "leagues") {
      const World w = pes::platform::load_ml_world(edit);
      for (const auto& [id, r] : w.reg_words)
        if (is_first_league_period(period_of(r)))
          for (uint32_t h : w.reg_teams.at(id)) std::printf("%u %d\n", h, id);
    } else if (cmd == "derbies") {
      const World w = pes::platform::load_ml_world(edit);
      for (const Match& m : w.matches)
        if (const auto r = w.reg_words.find(m.reg); r != w.reg_words.end() && is_league_type(period_of(r->second))) {
          const bool derby = pes::competition::get_relation(t.competitions.derbies, m.home, m.away).has_value(), rival = pes::competition::rival_eligible(t.competitions.rivals, m.home, m.away);
          if (derby || rival) std::printf("%u %d %d\n", m.record, derby, rival);
        }
    } else if (cmd == "titles") {  // the title races after today's match of the club
      World w = pes::platform::load_ml_world(edit);
      title_races_open(w);
      title_races_after_match(w);
      for (const TitleRace& r : w.title_races) std::printf("%d %d %d\n", r.reg, r.state, r.previous);
    } else if (cmd == "record") {
      size_t id = 0;
      std::string hex;
      std::cin >> id >> hex;
      const auto b = bytes_of(hex);
      const auto get = [&](size_t at, auto& v) { std::memcpy(&v, b.data() + at, sizeof v); };
      SceneRecord& r = records.at(id) = {};
      get(0xC, r.state), get(0x14, r.answer), get(0x1C, r.player), get(0x24, r.team), get(0x28, r.reg), get(0x2C, r.date), get(0x34, r.last_outcome);
      r.objective_changed = b.at(0x39) != 0;
      get(0x3A, r.places), get(0x40, r.players), get(0x58, r.teams), get(0x64, r.regs), get(0x6C, r.values), get(0x7C, r.dates);
      continue;
    } else if (cmd == "run") {
      ObjectiveMatch b;
      std::cin >> b.id >> b.reg >> b.state >> b.round;
      b.present = b.id != 0xFFFF && b.reg != 0xFFFF;
      World w = pes::platform::load_ml_world(edit);
      w.scenes = records;
      for (int id = 0; id < int(kSceneCount); ++id) {
        if (!scene_ported(id)) continue;
        const SceneOutcome o = scene_test(w, t, b, id);
        const SceneRecord& r = o.record;
        std::vector<uint8_t> image(0x88, 0);
        const auto set = [&](size_t at, const auto& v) { std::memcpy(image.data() + at, &v, sizeof v); };
        const auto word = [&](size_t at, uint32_t v) { set(at, v); };
        const SceneTables::Row& row = t.scenes.rows[size_t(id)];
        word(0, uint32_t(id)), word(4, uint32_t(row.series)), word(8, uint32_t(row.next)), word(0xC, r.state), word(0x14, r.answer), word(0x18, 3);
        set(0x1C, r.player), set(0x24, r.team), set(0x28, r.reg), set(0x2C, r.date), set(0x34, r.last_outcome);
        image[0x38] = 1, image[0x39] = r.objective_changed;
        set(0x3A, r.places), word(0x3C, 0xFFFFFFFFu);
        set(0x40, r.players), set(0x58, r.teams), set(0x64, r.regs), set(0x6C, r.values), word(0x78, 0x00FFFFFFu), set(0x7C, r.dates);
        std::printf("%d %d %s", id, o.unsupported ? 2 : int(o.shown), hex_of(image).c_str());
        if (o.message != 0) {
          World::Message m = new_message(o.message);
          if (o.message == msg::kSceneNews) m.w28 = uint16_t(id);
          m.date = w.date;
          std::vector<uint8_t> p(0x38, 0);
          const auto put = [&](size_t at, const auto& v) { std::memcpy(p.data() + at, &v, sizeof v); };
          put(0, m.id), put(4, m.a), put(0xC, m.b), put(0x14, m.c), put(0x1C, m.team), put(0x20, m.w20), put(0x22, m.pad22), put(0x24, m.w24);
          put(0x28, m.w28), put(0x2A, m.w2a), put(0x2C, m.w2c), put(0x30, m.w30), put(0x32, m.pad32), put(0x34, m.date);
          std::printf(" %s", hex_of(p).c_str());
        }
        std::printf("\n");
      }
    }
    std::printf("end\n");
    std::fflush(stdout);
  }
  return 0;
}

// oracle_prod dayrules <edit> <exe>: rules of the user club's day that no capture shows, for spec_day_rules.py. Commands on standard input, each on
// a fresh copy of the state:
//   train <entry> <field> <done> <days>   skill_training_step with that entry's target and progress; prints `T <progress> <target> <field value>
//                                         <messages 0x34> <their player> <their field>`
//   bonus <match record> <player>         pay_bonus_clauses on that match's day, the player's club taken as the user's and his clauses worth 1
//                                         (appearance), 10 (win), 100 (goal) and 1000 (clean sheet); prints `P <paid> <issues>`
//   outcome <match record> <other leg or -1> <level>  team_match_outcome for the home and the away club, with both matches set to 1-1 when `level`
//                                         is 1; prints `O <home> <away>`, -1 for not modelled
//   scorers <competition> <0 goals, 1 assists>  scorer_table; prints `S`, then player, team, rank and value per row
//   awards <competition>                  season_awards on the day of its last match; prints `A`, then kind, player, team, year and value per entry
//   month <competition>                   month_eleven on the date of the captured eleven; prints `M` and entries as `awards`
//   stars <n> (competition player)...     best_player_terms and player_of_year_terms with these best players of finished seasons; prints `R`, then player and hundredths for
//                                         each player who has any
//   year <date> <s0> <s1> <s2> <s3> <n> (competition player value)...  players_of_year_day with these best players of finished seasons; prints `Y`, per
//                                         kind the year, the published and decided places (player, team, votes) and the noted players (count, then
//                                         player, points, competition), and the generator's state. The next `year` goes on from here
//   terms <player> <offer value>          deserves_better_terms with one signed contract of that offer value; prints `B <0 or 1>`
int dayrules(const char* edit, const char* exe) {
  using namespace pes;
  const auto t = platform::read_ml_tables(exe);
  ml::World world = platform::load_ml_world(read_file(edit));
  // The awards of finished competitions are not in EditData; a career has made them by then (ml::awards_day), so make the league's here.
  if (const int league = ml::first_league_regulation(world, world.manager_club); ml::regulation_complete(world, league))
    world.awards[league] = ml::season_awards(world, t.competitions, league);
  std::string cmd;
  while (std::cin >> cmd) {
    ml::World w = world;
    if (cmd == "train") {
      size_t entry = 0;
      int field = 0, done = 0;
      uint32_t days = 0;
      std::cin >> entry >> field >> done >> days;
      for (auto& e : w.training) e.skill = ml::kNoSkill;
      auto& e = w.training.at(entry);
      e.skill = field;
      e.acc.at(size_t(field)) = int16_t(done);
      for (auto& m : w.messages) ml::message_clear(m);
      ml::skill_training_step(w, t.development, days);
      int posted = 0;
      uint64_t who = 0;
      int what = 0;
      for (const auto& m : w.messages) if (m.id == ml::msg::kSkillLearned) { ++posted; who = m.a; what = m.w28; }
      std::printf("T %d %d %d %d %llu %d\n", int(e.acc[size_t(field)]), e.skill, int(w.dev.at(size_t(e.ref & 0xFFFF)).f[size_t(field)]), posted, static_cast<unsigned long long>(who), what);
    } else if (cmd == "bonus") {
      uint32_t record = 0, player = 0;
      std::cin >> record >> player;
      const auto m = std::find_if(w.matches.begin(), w.matches.end(), [&](const ml::Match& x) { return x.record == record; });
      if (m == w.matches.end() || player >= w.players.size()) return 2;
      for (auto& team : w.teams) team.user = team.handle == w.players[player].team0;
      for (auto& x : w.matches) if (x.date == m->date && x.record != record) x.recorded = x.played = false;  // the day's match is this one
      ml::Contract c;
      c.status = 5;
      c.subject = player;
      c.options = {1, 10, 100, 1000};
      w.deals.station.contracts = {c};
      w.finance.expense = 0;
      std::vector<std::string> issues;
      ml::pay_bonus_clauses(w, m->date, &issues);
      std::printf("P %d %zu\n", w.finance.expense, issues.size());
    } else if (cmd == "outcome") {
      int record = 0, other = 0, level = 0;
      std::cin >> record >> other >> level;
      uint32_t home = 0, away = 0;
      for (auto& m : w.matches) {
        if (level && (int(m.record) == record || int(m.record) == other)) m.goals = {1, 1, 0, 0, 0, 0};
        if (int(m.record) == record) { home = m.home; away = m.away; }
      }
      std::printf("O %d %d\n", ml::team_match_outcome(w, record, home).value_or(-1), ml::team_match_outcome(w, record, away).value_or(-1));
    } else if (cmd == "scorers") {
      int reg = 0, assists = 0;
      std::cin >> reg >> assists;
      std::printf("S");
      for (const auto& r : ml::scorer_table(w, reg, assists != 0)) std::printf(" %u %u %d %d", r.player, r.team, r.rank, r.value);
      std::printf("\n");
    } else if (cmd == "awards" || cmd == "month") {
      int reg = 0;
      std::cin >> reg;
      std::vector<ml::World::Award> rows;
      if (cmd == "month") {
        w.date = w.monthly_eleven.date;
        rows = ml::month_eleven(w, t, reg);
      } else if (ml::gives_awards(t.competitions, reg)) {
        bool any = false;
        const uint32_t today = w.date;
        for (const auto& m : w.matches) if (m.reg == reg && (!any || ml::date_before(w.date, m.date))) { w.date = m.date; any = true; }
        if (!any) w.date = today;
        rows = ml::season_awards(w, t.competitions, reg);
      }
      std::printf("%c", cmd == "month" ? 'M' : 'A');
      for (const auto& r : rows) std::printf(" %d %u %u %d %d", r.kind, r.player, r.team, int(r.year), int(r.value));
      std::printf("\n");
    } else if (cmd == "stars") {
      int n = 0, reg = 0;
      uint32_t player = 0;
      w.awards.clear();
      for (std::cin >> n; n > 0 && std::cin >> reg >> player; --n) w.awards[reg].push_back({ml::award::kBestPlayer, player});
      std::printf("R");
      for (uint32_t p = 0; p < w.players.size(); ++p) if (const int v = ml::best_player_terms(w, p) + ml::player_of_year_terms(w, p)) std::printf(" %u %d", p, v);
      std::printf("\n");
    } else if (cmd == "year") {
      competition::Xorshift128 rng;
      int n = 0, reg = 0, value = 0;
      uint32_t player = 0;
      std::cin >> w.date >> rng.s[0] >> rng.s[1] >> rng.s[2] >> rng.s[3];
      w.awards.clear();
      for (std::cin >> n; n > 0 && std::cin >> reg >> player >> value; --n) {
        ml::World::Award a{ml::award::kBestPlayer, player};
        a.value = decltype(a.value)(value);
        w.awards[reg].push_back(a);
      }
      ml::players_of_year_day(w, t, rng);
      world.players_of_year = w.players_of_year;  // the steps of a year follow each other
      std::printf("Y");
      for (const auto& y : w.players_of_year) {
        std::printf(" %d", y.year);
        for (const auto* l : {&y.published, &y.decided}) for (const auto& q : *l) std::printf(" %u %u %d", q.player, q.team, q.votes);
        std::printf(" %zu", y.noted.size());
        for (const auto& c : y.noted) std::printf(" %u %d %d", c.player, c.points, c.reg);
      }
      std::printf(" %u %u %u %u\n", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
    } else if (cmd == "popularity") {  // the popularity awards of a day: date, the competitions' award tables. Out: the popularity of every player
      int n = 0, reg = 0;
      std::cin >> w.date;
      w.awards.clear();
      ml::World::Award award;
      for (std::cin >> n; n > 0 && std::cin >> reg >> award.kind >> award.player; --n) w.awards[reg].push_back(award);
      ml::popularity_awards_day(w, t.competitions);
      std::printf("P");
      for (const auto& p : w.players) std::printf(" %u", p.f13c);
      std::printf("\n");
    } else if (cmd == "market") {  // the coaches' moves of a day: date, generator
      competition::Xorshift128 rng;
      std::cin >> w.date >> rng.s[0] >> rng.s[1] >> rng.s[2] >> rng.s[3];
      w.coach_moves.clear();
      ml::draw_coach_moves(w, ml::coach_market_clubs(w), ml::make_date(2020, 1, 1), rng);
      std::printf("K");
      for (const auto& m : w.coach_moves) std::printf(" %u %u %u %d", m.coach, m.to, m.from, int(ml::day_number(m.date) - ml::day_number(ml::make_date(2020, 1, 1))));
      std::printf(" %u %u %u %u\n", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
    } else if (cmd == "offers") {  // a day of offers to the manager: date, its only calendar event, his club, nation and country, clubs with an open offer,
                                    // the club he asked (0: none), generator. Out: count and teams of the clubs, of the nations, count and (id, team) of the mails
      competition::Xorshift128 rng;
      int event = 0;
      size_t n = 0;
      uint32_t asked = 0;
      std::cin >> w.date >> event >> w.club_job >> w.national_job >> w.job.country >> n;
      w.manager_offers = {};
      for (size_t i = 0; i < n; ++i) { uint32_t team = 0; std::cin >> team; w.manager_offers.clubs.push_back({team, w.date, w.date}); }
      std::cin >> asked >> rng.s[0] >> rng.s[1] >> rng.s[2] >> rng.s[3];
      if (asked) w.manager_offers.request = {{asked, w.date}};
      w.manager_club = w.club_job;
      // The mark of the manager's club stays where the captured tables were sorted with it (it breaks ties); the offers read the post, not the mark.
      w.day = ml::calendar_row(w.date);
      auto& row = w.calendar[size_t(w.day)];
      const auto held = row;
      row = {};
      row[0] = {uint16_t(event), 0xFFFF, w.date};
      w.messages.assign(200, ml::new_message(0xFF));
      static const auto derbies = pes::platform::read_derbies((std::filesystem::path(exe).parent_path() / "Data").string());
      auto with = t;
      with.derbies = derbies;
      ml::manager_offers_day(w, with, w.date, rng);
      std::printf("O");
      for (const auto* l : {&w.manager_offers.clubs, &w.manager_offers.nations}) {
        const size_t from = l == &w.manager_offers.clubs ? n : 0;
        std::printf(" %zu", l->size() - from);
        for (size_t i = from; i < l->size(); ++i) std::printf(" %u", (*l)[i].team);
      }
      const auto mails = size_t(std::count_if(w.messages.begin(), w.messages.end(), [](const auto& m) { return m.id != 0xFF; }));
      std::printf(" %zu", mails);
      for (size_t i = 0; i < mails; ++i) std::printf(" %u %u", w.messages[i].id, w.messages[i].team);
      std::printf(" %u %u %u %u\n", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
      row = held;
    } else if (cmd == "coachyear") {  // a day of the coach of the year: date, its only calendar event, the block, generator
      competition::Xorshift128 rng;
      int event = 0;
      auto& y = w.coach_of_year;
      std::cin >> w.date >> event;
      for (auto* q : {&y.published, &y.decided}) std::cin >> q->coach >> q->club >> q->national;
      std::cin >> y.year;
      for (auto& c : y.winners) std::cin >> c.coach >> c.by_user;
      std::cin >> rng.s[0] >> rng.s[1] >> rng.s[2] >> rng.s[3];
      w.day = ml::calendar_row(w.date);
      auto& row = w.calendar[size_t(w.day)];
      row = {};
      row[0] = {uint16_t(event), 0xFFFF, w.date};
      ml::coach_of_year_day(w, rng);
      std::printf("Z");
      for (const auto* q : {&y.published, &y.decided}) std::printf(" %u %u %u", q->coach, q->club, q->national);
      std::printf(" %d", y.year);
      for (const auto& c : y.winners) std::printf(" %u %d", c.coach, c.coach != ml::kNoCoach && c.by_user);
      std::printf(" %u %u %u %u\n", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
    } else if (cmd == "terms") {
      uint32_t player = 0, value = 0;
      std::cin >> player >> value;
      ml::Contract c;
      c.id = uint16_t(w.deals.station.contracts.size());
      c.serial = c.id + 1;
      c.status = 5;
      c.subject = player;
      c.offer_value = value;
      w.deals.station.contracts.push_back(c);
      w.deals.entries.push_back(ml::reference(c));
      w.deals.entries_known = true;
      std::printf("B %d\n", int(ml::deserves_better_terms(w, t, player, w.date)));
    } else return 2;
    std::fflush(stdout);
  }
  return 0;
}

// oracle_prod scoutstep <exe>: commands on standard input, for spec_scout_step.py:
//   load <edit> | patch <offset> <hex> | plan <header hex> <entries hex> | block <0x92C bytes hex> | ratings <15 numbers> |
//   step <record> <mode byte> <s0> <s1> <s2> <s3> | quit
// `step` runs production scout::scout_step once on a copy of the block. Output: G generator words; B the three records; T the tracked refs;
// F per found entry ref code grade date club flag; S candidates, preference calls, tier-1 candidates, results before the choice, and the
// results of grade 6, 7 and 8; W the wake date to store (0xFFFFFFFF: none); I per issue; then `end`.
int scoutstep(const char* exe) {
  using namespace pes;
  const auto t = platform::read_ml_tables(exe);
  std::vector<uint8_t> edit;
  std::unique_ptr<ml::World> w;
  scout::ScoutTables st;
  scout::ClubPlan plan;
  scout::ScoutBlock block;
  const auto bytes = [](const std::string& h) {
    std::vector<uint8_t> b(h.size() / 2);
    for (size_t i = 0; i < b.size(); ++i) b[i] = uint8_t(std::stoul(h.substr(2 * i, 2), nullptr, 16));
    return b;
  };
  const auto word = [](const std::vector<uint8_t>& b, size_t at) { uint32_t v; std::memcpy(&v, &b.at(at + 3) - 3, 4); return v; };
  for (std::string line; std::getline(std::cin, line);) {
    std::istringstream in(line);
    std::string cmd, a, b;
    in >> cmd;
    if (cmd == "quit") break;
    if (cmd == "load") { in >> a; edit = read_file(a.c_str()); w.reset(); }
    else if (cmd == "patch") {
      size_t at = 0;
      in >> std::hex >> at >> a;
      const auto v = bytes(a);
      std::copy(v.begin(), v.end(), edit.begin() + std::ptrdiff_t(at));
      w.reset();
    } else if (cmd == "ratings") { for (auto& r : block.ratings) in >> r; }
    else if (cmd == "plan") {
      in >> a >> b;
      const auto h = bytes(a), e = bytes(b);
      plan = {};
      plan.team = word(h, 0);
      for (size_t i = 0; i < 13; ++i) { plan.starters_at[i] = h[0x188 + i]; plan.low[i] = h[0x195 + i]; }
      plan.average = h[0x1A2];
      for (size_t o = 0; o + 0x20 <= e.size(); o += 0x20) {
        scout::PlanEntry p;
        p.player = word(e, o) & 0xFFFF;
        p.slot = uint8_t(word(e, o + 8));
        p.rating = uint8_t(word(e, o + 0xC));
        p.reg_pos = int(word(e, o + 0x10));
        p.slot_pos = int(word(e, o + 0x14));
        p.age = int(word(e, o + 0x18));
        p.flags = word(e, o + 0x1C);
        plan.squad.push_back(p);
      }
    } else if (cmd == "block") {
      in >> a;
      const auto v = bytes(a);
      for (size_t r = 0; r < 3; ++r) block.records[r] = platform::load_scout_record(&v[r * 0x1E4]);
      for (size_t k = 0; k < 32; ++k) {
        const size_t o = 0x5AC + k * 0x1C;
        block.tracked[k] = {word(v, o) | uint64_t(word(v, o + 4)) << 32, word(v, o + 8), word(v, o + 0xC), word(v, o + 0x10), word(v, o + 0x14), v[o + 0x18], {}};
      }
    } else if (cmd == "step") {
      size_t record = 0;
      int mode = 0;
      competition::Xorshift128 rng;
      in >> record >> mode >> rng.s[0] >> rng.s[1] >> rng.s[2] >> rng.s[3];
      if (!w) {
        w = std::make_unique<ml::World>(platform::load_ml_world(edit));
        st = platform::load_scout_edit_tables(edit);
        platform::read_scout_filter_rows(exe, st);
      }
      auto run = block;
      scout::ScoutStepInput input;
      input.tables = &t;
      input.scout = &st;
      input.plan = &plan;
      input.mode = uint8_t(mode);
      const auto r = scout::scout_step(*w, run, record, input, rng);
      std::printf("G %u %u %u %u\nB ", rng.s[0], rng.s[1], rng.s[2], rng.s[3]);
      std::vector<uint8_t> out(3 * 0x1E4);
      for (size_t k = 0; k < 3; ++k) platform::store_scout_record(run.records[k], &out[k * 0x1E4]);
      for (uint8_t v : out) std::printf("%02x", v);
      std::printf("\nT");
      for (const auto& e : run.tracked) std::printf(" %llu", static_cast<unsigned long long>(e.ref));
      std::printf("\n");
      for (const auto& e : run.found) std::printf("F %llu %u %u %u %u %u\n", static_cast<unsigned long long>(e.ref), e.code, e.grade, e.date, e.club, e.flag);
      std::set<uint32_t> first_tier;
      for (const auto& [player, tier] : r.tiers) if (tier == 1) first_tier.insert(player);
      size_t tier1 = 0;
      std::array<size_t, 3> grades{};
      for (uint32_t c : r.candidates) tier1 += first_tier.count(c);
      for (const auto& e : r.results) if (e.grade >= 6 && e.grade <= 8) ++grades[e.grade - 6];
      std::printf("S %zu %zu %zu %zu %zu %zu %zu\n", r.candidates.size(), r.preference_calls, tier1, r.results.size(), grades[0], grades[1], grades[2]);
      std::printf("W %u\n", r.wake_date == ml::kDateInvalid ? 0xFFFFFFFFu : r.wake_date);
      for (const auto& s : r.issues) std::printf("I %s\n", s.c_str());
    }
    if (cmd == "step") { std::printf("end\n"); std::fflush(stdout); }
  }
  return 0;
}

// oracle_prod progress <cases.txt>: per line "fame all_max all_min team_max team_min f30 skill age" (decimal) -> the progress byte of
// production ml::compute_progress.
int progress(const char* cases) {
  std::ifstream in(cases);
  uint32_t fame, amax, amin, tmax, tmin;
  int f30, skill, age;
  while (in >> fame >> amax >> amin >> tmax >> tmin >> f30 >> skill >> age)
    std::printf("%d\n", pes::ml::compute_progress(fame, amax, amin, tmax, tmin, f30, skill != 0, age));
  return 0;
}

// oracle_prod devpass <exe> <edit.bin>: production ml::creation_dev_pass on the World loaded from the dump (its dev bytes as the dump
// holds them; the caller resets them to the load's values) -> per record "phase bucket progress pair0 pair1 pair2 pair3 mark".
int devpass(const char* exe, const char* edit) {
  std::ifstream f(edit, std::ios::binary);
  const std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  pes::ml::World w = pes::platform::load_ml_world(e);
  const auto t = pes::platform::read_ml_tables(exe);
  pes::ml::creation_dev_pass(w, t.development, t.development.dev, t.development.rating);
  for (const auto& d : w.dev)
    std::printf("%d %d %d %d %d %d %d %d\n", d.phase, d.bucket, d.progress, d.pairs[0], d.pairs[1], d.pairs[2], d.pairs[3], d.phase_mark);
  return 0;
}

// oracle_prod nations <exe> <edit.bin> <groups regulation> <cases.txt>: per line the group tables one after the other, then the table over all
// groups (team handles in hex, best first) -> the knockout's entrants in bracket order (production ml::national_knockout_entrants). The points of
// the teams' competition slots give the tables. The first line holds the knockout's match days as day:round:flags.
int nations(const char* exe, const char* edit, int groups, const char* cases) {
  auto w = pes::platform::load_ml_world(read_file(edit));
  const auto t = pes::platform::read_ml_tables(exe);
  const auto dates = pes::ml::season_detail::date_list(w, t.competitions, w.reg_words.at(groups).next).value();
  for (const auto& d : dates) std::printf("%d:%x:%d ", int(d.day), unsigned(d.round), int(d.flags));
  std::printf("\n");
  std::vector<int> children;
  for (const auto& [id, r] : w.reg_words) if (r.w76 == groups) children.push_back(id);
  std::ifstream in(cases);
  for (std::string line; std::getline(in, line);) {
    std::istringstream words(line);
    std::vector<uint32_t> h;
    for (std::string x; words >> x;) h.push_back(uint32_t(std::stoul(x, nullptr, 16)));
    const size_t n = h.size() / 2;
    children.push_back(groups);
    pes::ml::clear_competition_slots(w, children);
    children.pop_back();
    for (size_t i = 0; i < 2 * n; ++i) {
      auto& slots = w.teams.at(h[i] & 0x3FFF).competitions;
      auto& slot = i < n ? slots[0] : slots[1];
      slot = {};
      slot.reg = uint16_t(i < n ? children.at(i * children.size() / n) : groups);
      slot.points = uint8_t(2 * n - i);
    }
    for (uint32_t team : pes::ml::national_knockout_entrants(w, groups)) std::printf("%x ", team);
    std::printf("\n");
  }
  return 0;
}

// oracle_prod euplayoff <exe> <edit.bin> <reg> <cases.txt>: first line "id:period" of the country's split league (period 11, whose table is made of
// the others'), its first phase (12) and its two groups (13, 14), the play-off's sources. Then per line "<held club>... | <league> <club>... | <league> <club>..." (hex handles, best first)
// -> the clubs of production ml::detail::european_playoff_clubs with those tables.
int euplayoff(const char* exe, const char* edit, int reg, const char* cases) {
  using namespace pes::ml;
  auto w = pes::platform::load_ml_world(read_file(edit));
  const auto t = pes::platform::read_ml_tables(exe);
  std::set<int> leagues;
  for (const auto& [id, r] : w.reg_words)
    if (period_of(r) >= 11 && period_of(r) <= 14 && area_of(r) == area_of(w.reg_words.at(reg))) leagues.insert(id);
  for (int id : leagues) std::printf("%d:%d ", id, period_of(w.reg_words.at(id)));
  std::printf("\n");
  std::ifstream in(cases);
  for (std::string line; std::getline(in, line);) {
    clear_competition_slots(w, {leagues.begin(), leagues.end()});
    std::istringstream words(line);
    std::set<uint32_t> held;
    std::map<uint32_t, size_t> used;
    int league = -1;
    uint8_t points = 0;
    for (std::string x; words >> x;) {
      if (x == "|") { words >> league; points = 200; continue; }
      const uint32_t h = uint32_t(std::stoul(x, nullptr, 16));
      if (league < 0) { held.insert(h); continue; }
      auto& slot = w.teams.at(h & 0x3FFF).competitions.at(used[h]++);
      slot = {};
      slot.reg = uint16_t(league);
      slot.points = points--;
    }
    for (uint32_t h : detail::european_playoff_clubs(w, t.competitions, reg, held)) std::printf("%x ", h);
    std::printf("\n");
  }
  return 0;
}

// oracle_prod sort <cases.txt>: per line the recursion budget and the values -> the order of the entries' indices after competition::msvc_sort's
// introsort, highest value first. A budget of 0 is the heap sort from the start.
int sort_order(const char* cases) {
  std::ifstream in(cases);
  for (std::string line; std::getline(in, line);) {
    std::istringstream words(line);
    std::ptrdiff_t budget = 0;
    words >> budget;
    std::vector<std::pair<int, int>> v;
    for (int x; words >> x;) v.push_back({x, int(v.size())});
    const auto higher = [](const auto& a, const auto& b) { return a.first > b.first; };
    pes::competition::detail::MsvcSort<std::pair<int, int>, decltype(higher)> s{v, higher};
    s.sort(0, std::ptrdiff_t(v.size()), budget);
    for (const auto& [value, index] : v) std::printf("%d ", index);
    std::printf("\n");
  }
  return 0;
}

int main(int argc, char** argv) {
  if (argc >= 3 && std::string(argv[1]) == "sort") return sort_order(argv[2]);
  if (argc >= 6 && std::string(argv[1]) == "euplayoff") return euplayoff(argv[2], argv[3], std::stoi(argv[4]), argv[5]);
  if (argc >= 6 && std::string(argv[1]) == "nations") return nations(argv[2], argv[3], std::stoi(argv[4]), argv[5]);
  if (argc >= 4 && std::string(argv[1]) == "devpass") return devpass(argv[2], argv[3]);
  if (argc >= 3 && std::string(argv[1]) == "progress") return progress(argv[2]);
  if (argc >= 4 && std::string(argv[1]) == "devphase") return devphase(argv[2], argv[3]);
  if (argc >= 5 && std::string(argv[1]) == "training") return training(argv[2], argv[3], argv[4]);
  if (argc >= 3 && std::string(argv[1]) == "scoutstep") return scoutstep(argv[2]);
  if (argc >= 4 && std::string(argv[1]) == "dayrules") return dayrules(argv[2], argv[3]);
  if (argc >= 4 && std::string(argv[1]) == "devstep") return devstep(argv[2], argv[3]);
  if (argc >= 5 && std::string(argv[1]) == "importance") return importance(argv[2], argv[3], argv[4]);
  if (argc >= 4 && std::string(argv[1]) == "fieldscan") return fieldscan(argv[2], argv[3]);
  if (argc >= 5 && std::string(argv[1]) == "seed") return seed(argv[2], argv[3], argv[4], argc >= 6 ? std::stoull(argv[5], nullptr, 16) : 0xFFFFFFFFull);
  if (argc >= 3 && std::string(argv[1]) == "roundtrip") return roundtrip(argv[2]);
  if (argc >= 3 && std::string(argv[1]) == "days") return days(argv[2]);
  if (argc >= 4 && std::string(argv[1]) == "autolineup") return autolineup(argv[2], argv[3]);
  if (argc >= 9 && std::string(argv[1]) == "usersim") {
    uint32_t s[4];
    for (int i = 0; i < 4; ++i) s[i] = uint32_t(std::stoul(argv[5 + i], nullptr, 16));
    return usersim(argv[2], argv[3], uint32_t(std::stoul(argv[4])), s);
  }
  if (argc >= 10 && std::string(argv[1]) == "typed" && std::string(argv[2]) == "remap") return typed("remap", argv[3], argv[4], argv + 5, argv[9]);
  if (argc >= 7 && std::string(argv[1]) == "typed" && std::string(argv[2]) == "normalize") return typed("normalize", argv[3], argv[4], argv + 5, argv[6]);
  if (argc >= 6 && std::string(argv[1]) == "deps") return deps(argv[2], argv[3], argv[4], argv[5]);
  if (argc >= 5 && std::string(argv[1]) == "remap") return remap(argv[2], argv[3], argv[4]);
  if (argc >= 6 && std::string(argv[1]) == "normalize") return normalize(argv[2], argv[3], std::string(argv[4]) != "0", argv[5]);
  if (argc >= 3 && std::string(argv[1]) == "kinds") {
    for (int k : pes::platform::read_lineup_rebuild_kinds(argv[2])) std::printf("%d\n", k);
    return 0;
  }
  if (argc >= 9 && std::string(argv[1]) == "boost") return boost(argv + 2);
  if (argc >= 3 && std::string(argv[1]) == "objectives") return objectives(argv[2]);
  if (argc >= 3 && std::string(argv[1]) == "scenes") return scenes(argv[2]);
  if (argc >= 9 && std::string(argv[1]) == "retire") return retire(argv[2], argv[3], std::atoi(argv[4]) != 0, argv + 5);
  if (argc >= 3 && std::string(argv[1]) == "ranking") return ranking(argv[2], argc >= 4 ? argv[3] : nullptr);
  if (argc >= 3 && std::string(argv[1]) == "fields") return fields(argv[2]);
  if (argc >= 5 && std::string(argv[1]) == "strength") return strength(argv[2], argv[3], argc - 4, argv + 4);
  std::fprintf(stderr, "usage: oracle_prod fields <edit> | strength <edit> <exe> <handle>...\n");
  return 2;
}
