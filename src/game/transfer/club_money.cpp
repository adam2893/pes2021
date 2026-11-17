// Fees and CPU club budgets of the behavioural transfer model; see club_money.h for what is the game's and what is ours.
#include "transfer/club_money.h"
#include <algorithm>
#include <cmath>

namespace pes::transfer {
namespace {

// Median of the non-zero market values of club players by rating bin [r, r + 2), probe 42 (8 July 2021), anchored at the bin's middle.
struct Anchor { int rating; double value; };
constexpr Anchor kValue[] = {{59, 500}, {61, 500}, {63, 1000}, {65, 1500}, {67, 3000}, {69, 4500}, {71, 6500}, {73, 12000}, {75, 20000},
                             {77, 40000}, {79, 72000}, {81, 145000}, {83, 240000}, {85, 360000}, {87, 560000}, {89, 640000}, {91, 760000}};
constexpr int kAnchors = int(sizeof kValue / sizeof kValue[0]);

constexpr double kMonthlyShare = 0.0092;     // the user's transfer-budget rise / squad wages (15,948 / 1,733,900 on 1 July 2021)
constexpr int64_t kMinAnnualIncome = 1500;   // ours: a club with a cheap squad still has some money (150,000 EUR)
constexpr double kStartYears = 1.5, kCapYears = 2.0;

int64_t cap_of(const Club& c) { return int64_t(kCapYears * double(annual_income(c))); }

}  // namespace

int64_t market_value(int rating, int age) {
  double v;
  if (rating <= kValue[0].rating) v = kValue[0].value * std::pow(0.8, kValue[0].rating - rating);
  else if (rating >= kValue[kAnchors - 1].rating) v = kValue[kAnchors - 1].value;
  else {
    int i = 0;
    while (kValue[i + 1].rating < rating) ++i;
    const double t = double(rating - kValue[i].rating) / double(kValue[i + 1].rating - kValue[i].rating);
    v = std::exp(std::log(kValue[i].value) * (1 - t) + std::log(kValue[i + 1].value) * t);
  }
  if (age > 30) v *= std::max(0.3, 1.0 - 0.12 * (age - 30));
  return std::max<int64_t>(100, int64_t(std::llround(v)));
}

int64_t deal_fee(const Player& p, DealKind kind) { return kind == DealKind::Perm ? market_value(p.rating, p.age) : 0; }

int64_t annual_income(const Club& c) {
  int64_t bill = 0;
  for (const Player& p : c.squad) bill += p.wage;
  return std::max(kMinAnnualIncome, int64_t(std::llround(12 * kMonthlyShare * double(bill))));
}

bool can_afford(const Club& buyer, int64_t fee) { return buyer.budget >= fee; }

void apply_fee(Club& seller, Club& buyer, int64_t fee) {
  buyer.budget -= fee;
  seller.budget = std::min(seller.budget + fee, std::max(cap_of(seller), seller.budget));  // a sale never pushes a club over its cap; one already over keeps what it has
}

void ensure_budgets(World& w) {
  if (!w.use_budgets) return;
  for (Club& c : w.clubs) if (c.budget < 0) c.budget = int64_t(kStartYears * double(annual_income(c)));
}

void season_refresh(World& w) {
  if (!w.use_budgets) return;
  ensure_budgets(w);
  for (Club& c : w.clubs) c.budget = std::min(cap_of(c), c.budget + annual_income(c));
}

}  // namespace pes::transfer
