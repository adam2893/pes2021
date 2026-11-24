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
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include <map>
#include <memory>
#include <sstream>

#include "competition/club_ranking.h"
#include "contract_remap.h"
#include "record_io.h"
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

int main(int argc, char** argv) {
  if (argc >= 3 && std::string(argv[1]) == "roundtrip") return roundtrip(argv[2]);
  if (argc >= 5 && std::string(argv[1]) == "remap") return remap(argv[2], argv[3], argv[4]);
  if (argc >= 6 && std::string(argv[1]) == "normalize") return normalize(argv[2], argv[3], std::string(argv[4]) != "0", argv[5]);
  if (argc >= 3 && std::string(argv[1]) == "kinds") {
    for (int k : pes::platform::read_lineup_rebuild_kinds(argv[2])) std::printf("%d\n", k);
    return 0;
  }
  if (argc >= 3 && std::string(argv[1]) == "fields") return fields(argv[2]);
  if (argc >= 5 && std::string(argv[1]) == "strength") return strength(argv[2], argv[3], argc - 4, argv + 4);
  std::fprintf(stderr, "usage: oracle_prod fields <edit> | strength <edit> <exe> <handle>...\n");
  return 2;
}
