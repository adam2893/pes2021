// The draw and the trade of a Random Selection Match on made-up players.
#include <algorithm>
#include <cstdio>
#include <map>
#include <random>
#include <set>

#include "ml/random_selection.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

namespace {
// `each` players for every position, rated 90 downwards; a player can only play his own position.
ml::Pool pool(uint32_t first, uint32_t each) {
  ml::Pool p;
  for (uint32_t i = 0; i < each * 13; ++i) {
    ml::Drawable d{.player = first + i, .id = 100000 - first - i, .position = int(i % 13), .rating = 90 - int(i / 13)};
    d.ability[size_t(d.position)] = 2;
    p.push_back(d);
  }
  return p;
}
}  // namespace

int main() {
  std::mt19937 lots(7);
  const ml::Chance chance{[&](uint32_t n) { return std::uniform_int_distribution<uint32_t>(0, n - 1)(lots); }, [&] { return std::uniform_real_distribution<float>(0, 1)(lots); }};

  // The pick: its ends, its middle, and that it prefers the front.
  CHECK(ml::normal_place(1, 0.15f, 0.36f, 0.9f) == 0);
  CHECK(ml::normal_place(100, 0.15f, 0.36f, 0) == 0 && ml::normal_place(100, 0.15f, 0.36f, 0.99999f) >= 98);
  CHECK(ml::normal_place(101, 0.5f, 0.36f, 0.5f) == 50);
  size_t front = 0;
  for (int i = 0; i < 10000; ++i) front += ml::normal_place(100, 0.15f, 0.36f, chance.unit()) < 50;
  CHECK(front > 7200 && front < 7900);                       // the distribution says 75.4 in 100
  for (int i = 0; i < 1000; ++i) CHECK(ml::normal_place(24, 0, 0.04f, chance.unit()) <= 4);

  // Too few players, each side alone and the two together.
  const ml::Pool many = pool(0, 8), others = pool(1000, 8), few = pool(2000, 1);
  CHECK(!ml::too_few(many, others).home && !ml::too_few(many, others).away && !ml::too_few(many, many).home);
  CHECK(!ml::too_few(few, many).away && ml::too_few(few, many).home && ml::too_few(many, few).away);
  const ml::Pool shared = pool(0, 3);                        // 3 goalkeepers: enough for one side, not for two
  CHECK(!ml::too_few(shared, others).home && ml::too_few(shared, shared).home && ml::too_few(shared, shared).away);
  CHECK(!ml::draw_squads(few, many, chance));

  // Both sides from the same players: nobody twice, and each position filled as the rule asks.
  for (int round = 0; round < 50; ++round) {
    const auto squads = ml::draw_squads(many, many, chance);
    CHECK(squads);
    if (!squads) break;
    std::set<uint32_t> all;
    for (const ml::Squad& s : *squads) {
      CHECK(s.size() == ml::kDrawnSquad);
      all.insert(s.begin(), s.end());
      std::map<uint32_t, int> at;
      for (const uint32_t p : s) ++at[p % 13];
      CHECK(at[0] == 2 && at[1] >= 3 && at[2] >= 1 && at[3] >= 1 && at[4] + at[5] >= 3 && at[12] >= 2);
      CHECK(many[s[0]].rating == 90);                       // thirteen have it: the ten best are among them
    }
    CHECK(all.size() == 2 * ml::kDrawnSquad);
  }

  // The trade: both get whom they want; one is stopped; both are.
  const std::array<ml::Squad, 2> start{{{1, 2, 3, 4}, {11, 12, 13, 14}}};
  auto squads = start;
  auto r = ml::settle({{{.target = 12, .kept = 1, .unwanted = 4}, {.target = 2, .kept = 11, .unwanted = 14}}}, squads);
  CHECK(!r.kept[0] && !r.kept[1] && squads[0] == (ml::Squad{1, 12, 3, 4}) && squads[1] == (ml::Squad{11, 2, 13, 14}));
  squads = start;
  r = ml::settle({{{.target = 12, .kept = 2, .unwanted = 4}, {.target = 2, .kept = 11, .unwanted = 14}}}, squads);
  CHECK(r.kept[0] && !r.kept[1] && squads[0] == (ml::Squad{1, 2, 3, 12}) && squads[1] == (ml::Squad{11, 4, 13, 14}));
  squads = start;
  r = ml::settle({{{.target = 11, .kept = 2, .unwanted = 4}, {.target = 2, .kept = 11, .unwanted = 14}}}, squads);
  CHECK(r.kept[0] && r.kept[1] && squads[0] == (ml::Squad{1, 2, 3, 14}) && squads[1] == (ml::Squad{11, 12, 13, 4}));

  std::printf("%d failures\n", fails);
  return fails != 0;
}
