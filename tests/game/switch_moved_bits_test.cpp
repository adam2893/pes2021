// The order of the 1 July step around +0x13C bits 4 and 5 ("moved"; MLDay_Players_ClearStatusBits45 0x14156BE90) with the original search on: cleared
// before the day's work, then set on the players who move that day. The search index drops every record that has them, so a player back from a loan
// must have lost them when the index is built. Expected, on the port's switch from probe 48's 30 June 2022 and on the game's own 1 July dump:
//   1. exactly the players who changed club by a deal of the day have the bits; returned loan players and all others do not;
//   2. returned loan players stand in the port's search index with live entries.
// Needs PES_DATA and PES_PRIVATE (77 otherwise).
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/season_run.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static World load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(f)), {});
  return raw.empty() ? World{} : pes::platform::load_ml_world(raw);
}

struct Counts { size_t movers = 0, movers_set = 0, returned = 0, returned_set = 0, others_set = 0; };
static Counts count(const World& a, const World& b) {
  Counts c;
  for (size_t i = 0; i < a.players.size(); ++i) {
    const Player &p = a.players[i], &q = b.players[i];
    if (!a.dev[i].present || !b.dev[i].present || q.age < p.age) continue;  // a reset record
    const bool set = (q.w13c & 0x30) != 0, moved = q.team0 != 0xFFFFFFFFu && q.team0 != p.team0;
    if (moved && p.loan_end && !q.loan_end && q.team0 == p.loan_owner) { ++c.returned; c.returned_set += set; }
    else if (moved) { ++c.movers; c.movers_set += set; }
    else c.others_set += set;
  }
  return c;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const MlTables t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  const World a = load(std::string(priv) + "/probe48/edit48_5.bin"), game = load(std::string(priv) + "/probe48/edit48_6.bin");
  if (a.players.empty() || game.players.empty() || !t.complete()) { std::printf("probe 48 dumps or tables missing: skipped\n"); return 77; }
  World w = a;
  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  MlOptions o;
  o.agent_transfers = true;
  run_until(w, t, rng, make_date(2022, 7, 1), o);
  for (const auto& [name, b] : {std::pair<const char*, const World&>{"game", game}, {"port", w}}) {
    const Counts c = count(a, b);
    std::printf("%s: movers %zu, bits set on %zu; returned loans %zu, set on %zu; others set %zu\n", name, c.movers, c.movers_set, c.returned, c.returned_set, c.others_set);
    CHECK(c.movers > 10 && c.movers_set == c.movers);  // not empty; how many depends on the search cycle, which a dump does not hold
    CHECK(c.returned > 380 && c.returned_set == 0 && c.others_set == 0);
  }
  size_t live = 0;
  for (const auto& bucket : w.agents.index.buckets)
    for (const SearchIndexEntry& e : bucket) {
      const Player &p = a.players[e.player], &q = w.players[e.player];
      live += e.flags != 0 && p.loan_end && !q.loan_end && q.team0 == p.loan_owner;
    }
  std::printf("returned loan players with a live index entry: %zu\n", live);
  CHECK(live > 350);
  return fails ? 1 : 0;
}
