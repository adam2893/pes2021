// The setup's scouting pass FUN_140F31E50 (scout/club_plan.h, squad_mix.h, search_layers.h) against probe 65b's emulated game: the oracle
// src/tools/oracle/spec_transfersteps.py runs MLSetup_TransferSteps_Run from the full-memory minidump at its entry and saves EditData at
// FUN_140F31E50's entry (emu65b_31e50_in.bin) and at the end (emu65b_ts_out.bin), and the four Random_ShuffleMsvc lists
// (oracle/scratch/ts65b_shuffles.txt). The emulation's end generator equals the state probe 65b logged after FUN_140F31E50.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
//
// Asserted, from the entry EditData:
//   - every player's +0x148 after mark_listed_players equals the emulated game's (bits 17 and 18 set, nothing else changed);
//   - every team's squad mix equals the emulated game's (+0x64C..+0x657);
//   - the four layer lists equal the game's before and after the shuffle, and the generator ends on probe 65b's logged state.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "scout/club_plan.h"
#include "scout/search_layers.h"
#include "scout/squad_mix.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return std::vector<uint8_t>((std::istreambuf_iterator<char>(f)), {});
}

static std::vector<uint32_t> words(const std::string& hex) {
  std::vector<uint32_t> out;
  for (size_t i = 0; i + 8 <= hex.size(); i += 8) {
    uint32_t v = 0;
    for (int b = 3; b >= 0; --b) v = v << 8 | uint32_t(std::stoul(hex.substr(i + size_t(b) * 2, 2), nullptr, 16));
    out.push_back(v);
  }
  return out;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const std::string dir = std::string(priv) + "/probe65/out/";
  const auto ein = slurp(dir + "emu65b_31e50_in.bin"), eout = slurp(dir + "emu65b_ts_out.bin");
  if (ein.empty() || eout.empty()) { std::printf("probe 65b emulated EditData missing: skipped\n"); return 77; }
  const ml::MlTables t = platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  CHECK(t.development.rating.complete() && t.transfers.renew.loaded && t.transfers.search.loaded);
  const ml::World in = platform::load_ml_world(ein), out = platform::load_ml_world(eout);

  // FUN_140F32470: the listing bits.
  ml::World w = in;
  const size_t changed = scout::mark_listed_players(w, t);
  size_t bad = 0, want_changed = 0;
  for (size_t i = 0; i < w.players.size(); ++i) {
    if (in.players[i].f148 != out.players[i].f148 || in.players[i].f14a != out.players[i].f14a) ++want_changed;  // listing bits: f14a (C26a)
    if (w.players[i].f148 != out.players[i].f148 || w.players[i].f14a != out.players[i].f14a) {
      if (bad < 10) std::printf("player %zu: +0x148 %08x, game %08x (entry %08x)\n", i, w.players[i].f148, out.players[i].f148, in.players[i].f148);
      ++bad;
    }
  }
  std::printf("listing bits: %zu players changed (game %zu), %zu mismatches\n", changed, want_changed, bad);
  CHECK(bad == 0 && changed == want_changed && changed > 4000);

  // FUN_140F31EF0: the squad mix.
  scout::build_squad_mixes(w);
  size_t mix_bad = 0, mixed = 0;
  for (size_t k = 0; k < w.teams.size(); ++k) {
    const auto &a = w.teams[k], &b = out.teams[k];
    if (scout::agent_club(a) && !a.roster.empty()) ++mixed;
    if (a.mix_region != b.mix_region || a.mix_region_share != b.mix_region_share || a.mix_age_share != b.mix_age_share) {
      if (mix_bad < 10) std::printf("team %zu (%08x): region %04x share %d age %d/%d/%d, game %04x %d %d/%d/%d\n", k, a.handle, a.mix_region[0],
                                    a.mix_region_share[0], a.mix_age_share[0], a.mix_age_share[1], a.mix_age_share[2], b.mix_region[0],
                                    b.mix_region_share[0], b.mix_age_share[0], b.mix_age_share[1], b.mix_age_share[2]);
      ++mix_bad;
    }
  }
  std::printf("squad mix: %zu teams written, %zu mismatches\n", mixed, mix_bad);
  CHECK(mix_bad == 0 && mixed == 555);

  // FUN_140F31E80: the layer lists and their shuffles, from the generator at TransferSteps' entry (no draw before FUN_140F31E50).
  std::ifstream sf(std::string(priv) + "/oracle/scratch/ts65b_shuffles.txt");
  std::vector<std::pair<std::vector<uint32_t>, std::vector<uint32_t>>> game;
  for (std::string line; std::getline(sf, line);) {
    std::istringstream ls(line);
    std::string ret, first, n, before, a, b;
    ls >> ret >> first >> n >> before >> a >> b;
    game.push_back({words(a), words(b)});
  }
  if (game.size() != 4) {
    std::printf("shuffle record missing: layer check skipped\n");
  } else {
    competition::Xorshift128 rng;
    rng.s = {0x3F982801, 0xBE7DCA10, 0x891376E2, 0x12B10FF2};
    for (int l = 0; l < 4; ++l) CHECK(scout::layer_clubs(w, t.transfers.search, l) == game[size_t(l)].first);
    const auto layers = scout::build_search_layers(w, t.transfers.search, rng);
    for (int l = 0; l < 4; ++l) {
      std::printf("layer %d: %zu clubs\n", l, layers[size_t(l)].clubs.size());
      CHECK(layers[size_t(l)].clubs == game[size_t(l)].second);
    }
    CHECK((rng.s == std::array<uint32_t, 4>{0x9767AA4C, 0x52074700, 0x5A877F54, 0x8C19BA6E}));
  }
  std::printf("%s (%d failures)\n", fails ? "FAIL" : "ok", fails);
  return fails ? 1 : 0;
}
