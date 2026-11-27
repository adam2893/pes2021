// Constructor stages K1 and K3: the player and development records built from the installed files (platform::career_player_files,
// ml::creation_population, ml::build_players), compared with the probe 52 creation boundary (Arsenal run 1, 1 July 2020, before the
// automatic July) through ml::compare_worlds. The dump is the expected result only. Needs PES_DATA and PES_PRIVATE (skips with 77 otherwise).
//
// Asserted: the player population and record order (every reference player built, no other, each at the reference position); every
// deterministic player and dev field outside BuiltPlayers::provisional equal for every player, the state nibble included.
// The wage and the contract are set by the contract remap (K7), after this stage: construct_world_test (probe 52) and
// career_contracts_test (probe 64) assert them exactly for every player.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "ml/career_players.h"
#include "ml/world_diff.h"
#include "ml/start_type.h"
#include "pc/career_files.h"
#include "pc/editdata.h"
#include "vfs/vfs.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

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
  const auto clubs = platform::career_clubs(v, exe);
  auto files = platform::career_player_files(v, exe, clubs, platform::career_team_files(v, exe, clubs));
  // RebuildFromList's start-type step (Club Team Lineup, as probe 52): the special club's state-10 records become state 2 with no team
  {
    std::map<uint32_t, std::vector<uint32_t>> rosters;
    for (const auto& [id, cc] : clubs) rosters[id] = cc.roster;
    ml::rebuild_user_squad(files, rosters, 0, false);
  }
  const ml::BuiltPlayers b = ml::build_players(files, clubs);
  ml::World got;
  got.players = b.players;
  got.dev = b.dev;
  std::printf("players built %zu (reference %zu)\n", got.players.size(), ref.players.size());
  CHECK(got.players.size() == ref.players.size());

  size_t order_same = 0;
  for (size_t i = 0; i < ref.players.size() && i < got.players.size(); ++i) order_same += ref.players[i].id30 == got.players[i].id30;
  std::printf("record order: %zu of %zu positions hold the same player\n", order_same, ref.players.size());
  CHECK(order_same == ref.players.size());

  const auto d = ml::compare_worlds(ref, got, b.provisional);
  size_t players_only_ref = 0, players_only_got = 0;
  std::printf("player and dev fields:\n");
  for (const auto& s : d.fields) {
    if (s.field.rfind("player.", 0) != 0 && s.field.rfind("dev.", 0) != 0) continue;
    if (s.field == "player.age") { players_only_ref = s.only_ref; players_only_got = s.only_got; }
    const char* cls = s.cls == ml::FieldClass::Provisional ? "provisional" : s.cls == ml::FieldClass::Drawn ? "drawn" : "deterministic";
    std::printf("  %-22s %-13s %5zu of %5zu equal%s\n", s.field.c_str(), cls, s.equal, s.compared, s.equal == s.compared ? "" : "  <-");
    if (s.cls == ml::FieldClass::Provisional) continue;
    if (s.cls == ml::FieldClass::Drawn) continue;
    CHECK(s.equal == s.compared);
  }
  std::printf("players only in the reference %zu, only built %zu\n", players_only_ref, players_only_got);
  CHECK(players_only_ref == 0 && players_only_got == 0);
  std::printf(fails ? "FAILED\n" : "career_players ok\n");
  return fails ? 1 : 0;
}
