// The players' shirt numbers (ml/shirt_numbers.h).
//  1. The rule on made-up squads: the number he wants, the numbers of his position, the lowest free one, none left; the exchange of two numbers; a save from
//     before the numbers were kept.
//  2. Captured careers (needs PES_PRIVATE, else 77): between two memory dumps a few days apart every player who stays keeps his number, and every player
//     who has joined has the number the rule gives him in the squad as it is after the day.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/shirt_numbers.h"
#include "pc/editdata.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {
// One club with a player for every given (position, number).
ml::World club_of(const std::vector<std::pair<int, uint16_t>>& players) {
  ml::World w;
  w.teams.resize(1);
  w.teams[0].handle = 101u << 14;
  w.teams[0].kind = 1;
  for (const auto& [position, number] : players) {
    w.teams[0].roster.push_back(uint32_t(w.players.size()));
    w.players.emplace_back();
    w.players.back().team0 = w.teams[0].handle;
    w.players.back().shirt = number;
    w.dev.emplace_back();
    w.dev.back().f[0] = position;
  }
  return w;
}
uint16_t next(ml::World w, int position, uint16_t wanted = 0) {
  w.players.emplace_back();
  w.players.back().shirt_wanted = wanted;
  w.dev.emplace_back();
  w.dev.back().f[0] = position;
  return ml::shirt_for(w, w.teams[0], uint32_t(w.players.size() - 1));
}

void rule() {
  const ml::World none = club_of({});
  CHECK(next(none, 0) == 1 && next(none, 1) == 2 && next(none, 2) == 5 && next(none, 8) == 7 && next(none, 12) == 9);
  CHECK(next(none, 12, 77) == 77);
  const ml::World some = club_of({{0, 1}, {0, 12}, {0, 16}, {1, 2}, {1, 3}, {1, 4}, {12, 77}});
  CHECK(next(some, 12, 77) == 9);     // the wanted number is taken
  CHECK(next(some, 0) == 13);         // a fourth goalkeeper: from 12 on
  CHECK(next(some, 1) == 5);          // a fourth centre back: the lowest free one
  std::vector<std::pair<int, uint16_t>> full;
  for (uint16_t n : {9, 10, 11, 18, 20, 21}) full.push_back({12, n});
  CHECK(next(club_of(full), 12) == 4);   // not 1, and not the defenders' 2 and 3
  full.push_back({4, 4});
  CHECK(next(club_of(full), 12) == 5);
  full.clear();
  for (uint16_t n = 1; n <= ml::kHighestShirt; ++n) full.push_back({5, n});
  CHECK(next(club_of(full), 5) == ml::kNoShirtLeft);
}

void exchange() {
  ml::World w = club_of({{0, 1}, {1, 4}, {12, 9}});
  CHECK(ml::change_shirt(w, w.teams[0], 0, 4) && w.players[0].shirt == 4 && w.players[1].shirt == 1);
  CHECK(ml::change_shirt(w, w.teams[0], 2, 999) && w.players[2].shirt == 999 && w.players[0].shirt == 4);
  CHECK(!ml::change_shirt(w, w.teams[0], 2, 0) && !ml::change_shirt(w, w.teams[0], 2, 1000) && !ml::change_shirt(w, w.teams[0], 5, 7));
  std::erase(w.teams[0].roster, 1u);
  CHECK(!ml::change_shirt(w, w.teams[0], 1, 7));

  ml::World old = club_of({{0, 0}, {0, 0}, {1, 0}, {12, 0}});
  ml::complete_shirts(old);
  CHECK(old.players[0].shirt == 1 && old.players[1].shirt == 12 && old.players[2].shirt == 2 && old.players[3].shirt == 9);
}

ml::World dump(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  const std::vector<uint8_t> e((std::istreambuf_iterator<char>(f)), {});
  return e.empty() ? ml::World{} : platform::load_ml_world(e);
}

struct Count { size_t kept = 0, changed = 0, right = 0, wrong = 0; };
Count compare(const ml::World& before, const ml::World& after) {
  Count c;
  for (size_t k = 0; k < after.teams.size() && k < before.teams.size(); ++k) {
    const ml::Team& t = after.teams[k];
    if (!ml::is_club_team(t)) continue;
    const std::set<uint32_t> was(before.teams[k].roster.begin(), before.teams[k].roster.end());
    ml::Team so_far = t;
    std::erase_if(so_far.roster, [&](uint32_t p) { return !was.contains(p); });
    for (uint32_t p : t.roster) {
      if (was.contains(p)) { ++(before.players[p].shirt == after.players[p].shirt ? c.kept : c.changed); continue; }
      ++(ml::shirt_for(after, so_far, p) == after.players[p].shirt ? c.right : c.wrong);
      so_far.roster.push_back(p);
    }
  }
  return c;
}

void captured(const std::string& priv) {
  Count all;
  for (const std::vector<std::string>& career : {std::vector<std::string>{"probe114/out/edit114_20230802.bin", "probe114/out/edit114_20230804.bin", "probe114/out/edit114_20230805.bin",
                                                                          "probe114/out/edit114_20230807.bin", "probe114/out/edit114_20230808.bin"},
                                                 {"probe115/out/edit115_t2n2w1s0_20200801.bin", "probe115/out/edit115_t2n2w1s0_20200807.bin"}}) {
    ml::World before = dump(priv + "/" + career.front());
    for (size_t i = 1; i < career.size(); ++i) {
      ml::World after = dump(priv + "/" + career[i]);
      if (before.teams.empty() || after.teams.empty()) { std::printf("FAIL dump missing: %s\n", career[i].c_str()); ++fails; return; }
      const Count c = compare(before, after);
      std::printf("%s: kept %zu, changed %zu; joined, as the rule says %zu, other %zu\n", career[i].c_str(), c.kept, c.changed, c.right, c.wrong);
      all.kept += c.kept; all.changed += c.changed; all.right += c.right; all.wrong += c.wrong;
      before = std::move(after);
    }
  }
  CHECK(all.changed == 0 && all.wrong == 0 && all.right == 129);
}
}  // namespace

int main() {
  rule();
  exchange();
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv || !*priv) { std::printf("PES_PRIVATE unset: the captured careers are skipped\n"); return fails ? 1 : 77; }
  captured(priv);
  std::printf(fails ? "%d failures\n" : "ok\n", fails);
  return fails ? 1 : 0;
}
