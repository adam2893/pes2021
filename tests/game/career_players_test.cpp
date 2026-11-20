// Constructor stage K1: player and development records built from the installed files (platform::career_player_files, ml::build_players),
// compared with the probe 52 creation boundary (Arsenal run 1, 1 July 2020, before the automatic July) through ml::compare_worlds. The dump is
// the expected result only. Needs PES_DATA and PES_PRIVATE (skips with 77 otherwise).
//
// Asserted: every player and dev field outside BuiltPlayers::provisional equals the reference for every player both hold, except fame, wage
// and the state nibble of players whose reference state is 2, 3 or 4 (players without a club whose state source is not known; the
// constructor's placeholder is 1): their differences are counted and must be confined to them. The players only one side holds and the
// record order are reported, not asserted (the creation's selection of players without a club, and their order, are not known yet). The
// record order follows the K2 team record order (all 659 teams).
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
  const auto files = platform::career_player_files(v, exe, clubs, platform::career_team_files(v, exe, clubs).record_order);
  const ml::BuiltPlayers b = ml::build_players(files, clubs);
  ml::World got;
  got.players = b.players;
  got.dev = b.dev;
  std::printf("players built %zu (reference %zu); without a club (state placeholder, selection unresolved) %zu\n", got.players.size(), ref.players.size(),
              b.state_unknown);
  CHECK(b.selection_unresolved.size() == b.state_unknown);

  size_t order_same = 0;
  for (size_t i = 0; i < ref.players.size() && i < got.players.size(); ++i) order_same += ref.players[i].id30 == got.players[i].id30;
  std::printf("record order: %zu of %zu positions hold the same player\n", order_same, ref.players.size());

  const auto d = ml::compare_worlds(ref, got, b.provisional);
  std::map<uint32_t, int> ref_state;  // id -> reference state nibble
  for (size_t i = 0; i < ref.players.size(); ++i) ref_state[ref.players[i].id30] = ref.dev[i].state;
  // Fame, wage and state by player, to confine their differences to the unknown-state players.
  std::map<uint32_t, size_t> gi;
  for (size_t i = 0; i < got.players.size(); ++i) gi[got.players[i].id30] = i;
  size_t confined = 0, outside = 0;
  for (size_t i = 0; i < ref.players.size(); ++i) {
    const auto it = gi.find(ref.players[i].id30);
    if (it == gi.end()) continue;
    const auto& a = ref.players[i];
    const auto& g = got.players[it->second];
    const uint32_t keep = ~((0x7Fu << 18) | (0xFFFu << 6));  // w13c without morale (placeholder) and fame (compared on its own)
    const bool differs = a.f13c != g.f13c || a.wage != g.wage || ref.dev[i].state != got.dev[it->second].state || (a.w13c & keep) != (g.w13c & keep);
    if (!differs) continue;
    const int s = ref.dev[i].state;
    if (s >= 2 && s <= 4) ++confined;
    else {
      // w13c also holds morale (a placeholder): only fame, wage and state count here
      {
        ++outside;
        if (outside <= 5) std::printf("  id %u state %d: fame %u -> %u, wage %d -> %d\n", a.id30, s, a.f13c, g.f13c, a.wage, g.wage);
      }
    }
  }
  std::printf("fame / wage / state differences: %zu among the players whose state source is not known, %zu elsewhere\n", confined, outside);
  CHECK(outside == 0);

  const std::set<std::string> unknown_state = {"player.f13c", "player.wage", "dev.state", "player.w13c_other"};  // w13c_other holds the state nibble
  size_t players_only_ref = 0, players_only_got = 0;
  std::printf("player and dev fields:\n");
  for (const auto& s : d.fields) {
    if (s.field.rfind("player.", 0) != 0 && s.field.rfind("dev.", 0) != 0) continue;
    if (s.field == "player.age") { players_only_ref = s.only_ref; players_only_got = s.only_got; }
    const char* cls = s.cls == ml::FieldClass::Provisional ? "provisional" : s.cls == ml::FieldClass::Drawn ? "drawn" : "deterministic";
    std::printf("  %-22s %-13s %5zu of %5zu equal%s\n", s.field.c_str(), cls, s.equal, s.compared, s.equal == s.compared ? "" : "  <-");
    if (s.cls == ml::FieldClass::Provisional) continue;
    if (unknown_state.count(s.field)) continue;  // confined above
    if (s.cls == ml::FieldClass::Drawn) continue;
    CHECK(s.equal == s.compared);
  }
  std::printf("players only in the reference %zu, only built %zu\n", players_only_ref, players_only_got);
  CHECK(players_only_ref == 0);  // every reference player is built
  std::printf(fails ? "FAILED\n" : "career_players ok\n");
  return fails ? 1 : 0;
}
