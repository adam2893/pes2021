// Fees and budgets of the behavioural transfer model (src/game/transfer/club_money.h). Level 3 (ours): there is no game behaviour to replay, the game's CPU
// clubs have no money (FINDINGS 2026-11-17). Acceptance criteria, written first:
//  1. market_value rises with rating, hits the fitted anchors (71 -> 6,500, 81 -> 145,000), falls with age over 30 and never drops under 100.
//  2. Only permanent deals have a fee.
//  3. apply_fee moves exactly the fee from buyer to seller, except that a seller stays under its cap (money above it is the model's sink).
//  4. Nothing happens unless World::use_budgets; with it, ensure_budgets fills only unset budgets and season_refresh adds a year of income up to the cap.
//  5. In a synthetic world, a window of preseason days never lets a buyer pay more than its budget (no negative budget), every permanent deal carries
//     its market value as fee, the sum of the clubs' budgets changes only by the cap's losses, and the model still makes deals.
#include <algorithm>
#include <cstdio>
#include <vector>
#include "transfer/club_money.h"

using namespace pes::transfer;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

static World make_world(bool budgets) {
  World w;
  w.use_budgets = budgets;
  uint32_t id = 1;
  for (int c = 0; c < 40; ++c) {
    Club cl;
    cl.id = uint32_t(c);
    cl.tier = c % 11;
    cl.rating = 60 + c % 20;
    for (int k = 0; k < 28; ++k) {
      Player p;
      p.id = id++;
      p.rating = std::max(50, cl.rating - 6 + (k * 7) % 13);
      p.age = 19 + (k * 5) % 14;
      p.group = k < 3 ? 0 : k < 11 ? 1 : k < 20 ? 2 : 3;
      p.listed = k % 3 == 0 ? kTransferListed : 0;
      p.contract_end_year = 2022 + k % 4;
      p.wage = p.rating * p.rating / 2;
      cl.squad.push_back(p);
    }
    w.clubs.push_back(cl);
  }
  return w;
}
static int64_t total(const World& w) { int64_t s = 0; for (const Club& c : w.clubs) s += c.budget; return s; }

int main() {
  int64_t prev = 0;
  for (int r = 50; r <= 95; ++r) { const int64_t v = market_value(r, 25); CHECK(v >= prev, "value falls at %d", r); CHECK(v >= 100, "floor"); prev = v; }
  CHECK(market_value(71, 25) == 6500 && market_value(81, 25) == 145000, "anchors %lld %lld", (long long)market_value(71, 25), (long long)market_value(81, 25));
  CHECK(market_value(75, 36) < market_value(75, 30) && market_value(75, 45) >= market_value(75, 30) * 3 / 10 - 1, "age");
  Player p; p.rating = 75; p.age = 24;
  CHECK(deal_fee(p, DealKind::Perm) == market_value(75, 24), "perm fee");
  for (DealKind k : {DealKind::Loan, DealKind::Free, DealKind::Regen}) CHECK(deal_fee(p, k) == 0, "fee on a deal without one");

  Club a, b;
  a.budget = 100; b.budget = 1000;
  apply_fee(a, b, 300);
  CHECK(b.budget == 700 && a.budget == 400 && can_afford(b, 700) && !can_afford(b, 701), "apply_fee");
  Club rich; rich.squad.push_back(Player{}); rich.squad[0].wage = 100000;
  rich.budget = 2 * annual_income(rich) - 10;
  Club buyer; buyer.budget = 1000000;
  apply_fee(rich, buyer, 1000);
  CHECK(rich.budget == 2 * annual_income(rich) && buyer.budget == 999000, "seller cap: %lld", (long long)rich.budget);

  World off = make_world(false);
  ensure_budgets(off); season_refresh(off);
  CHECK(off.clubs[0].budget == -1, "budgets set while off");
  World w = make_world(true);
  w.clubs[3].budget = 5;
  ensure_budgets(w);
  CHECK(w.clubs[3].budget == 5 && w.clubs[0].budget > 0, "ensure_budgets");
  const int64_t b0 = w.clubs[0].budget;
  season_refresh(w);
  CHECK(w.clubs[0].budget == std::min(2 * annual_income(w.clubs[0]), b0 + annual_income(w.clubs[0])) && w.clubs[3].budget == 5 + annual_income(w.clubs[3]), "season_refresh");

  pes::competition::Xorshift128 rng;
  rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
  size_t perm = 0, priced = 0;
  const int64_t before = total(w);
  for (int day = 181; day <= 242; ++day) {
    for (const Deal& d : run_preseason_day(w, day, rng)) {
      if (d.kind == DealKind::Perm) { ++perm; priced += d.fee > 0; }
      else CHECK(d.fee == 0, "fee on a non-permanent deal");
    }
  }
  for (const Club& c : w.clubs) CHECK(c.budget >= 0, "club %u budget %lld", c.id, (long long)c.budget);
  CHECK(perm > 100 && priced == perm, "perm %zu priced %zu", perm, priced);
  CHECK(total(w) <= before, "money created: %lld -> %lld", (long long)before, (long long)total(w));
  std::printf("club_money: %zu permanent deals in a synthetic window, budgets %lld -> %lld\n", perm, (long long)before, (long long)total(w));
  return fails ? 1 : 0;
}
