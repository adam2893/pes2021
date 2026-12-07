// ml::creation_training's table eviction (MLUser_TrainingTable_Allocate, 0x141530880) on a synthetic squad: 80 squad players and 3
// loaned out by the user club. The table's 82 entries take the 80 and the first 2 loaned players; the third evicts the first loaned entry
// (pass B: loaned, loan owner the user team) and draws. A second case with nothing evictable gets no entry and no draw.
#include <cstdio>

#include "competition/league_order.h"
#include "ml/career_contracts.h"
#include "ml/career_growth.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  constexpr uint32_t kUser = 1u << 14 | 0, kOther = 2u << 14 | 1;
  auto world = [&](size_t squad, size_t loaned) {
    ml::World w;
    w.teams.resize(2);
    w.teams[0].handle = kUser;
    w.teams[0].user = true;
    w.teams[1].handle = kOther;
    for (size_t i = 0; i < squad + loaned; ++i) {
      ml::Player p;
      p.id30 = uint32_t(1000 + i);
      pes::team::DevSamplePlayer d;
      d.f[0xD] = 1;  // goalkeeper flag: all 28 abilities draw
      if (i < squad) {
        p.team0 = kUser;
        w.teams[0].roster.push_back(uint32_t(i));
      } else {
        p.team0 = kOther;
        ml::set_loan_flag(p, true);  // loaned
        p.loan_owner = kUser;
        w.teams[1].roster.push_back(uint32_t(i));
      }
      w.players.push_back(p);
      w.dev.push_back(d);
    }
    return w;
  };
  pes::team::SeasonDevTables dev;  // the 25 ability ids in Player_GetField order 0x0E..0x1F, 0x21..0x27 (goalkeeper ones 0x10, 0x1C-0x1F)
  for (size_t k = 0; k < dev.ids.size(); ++k) dev.ids[k] = int32_t(k < 18 ? 0x0E + k : 0x21 + (k - 18));
  pes::team::TrainingTables tt;
  tt.style_keys.assign(22, 0);  // every style key 0: the default kind is 0
  auto advances = [](size_t n) {
    competition::Xorshift128 r = ml::creation_generator(7);
    for (size_t k = 0; k < n; ++k) r.below(10000);
    return r.s;
  };
  {
    auto w = world(80, 3);
    auto rng = ml::creation_generator(7);
    CHECK(ml::creation_training(w, dev, tt, rng, nullptr) == 1);
    CHECK(rng.s == advances(83 * 28));
    CHECK(w.training.size() == 82 && (w.training[80].ref & 0xFFFF) == 82 && (w.training[81].ref & 0xFFFF) == 81);  // slot 80 evicted
  }
  {  // 82 squad players and 1 loaned: nothing evictable (pass A: all at the user team; no loaned entry): no entry, no draw
    auto w = world(82, 1);
    auto rng = ml::creation_generator(7);
    CHECK(ml::creation_training(w, dev, tt, rng, nullptr) == 0);
    CHECK(rng.s == advances(82 * 28));
  }
  std::printf(fails ? "FAILED\n" : "career_growth_unit ok\n");
  return fails ? 1 : 0;
}
