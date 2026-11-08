// Master League finance model against the probe dumps (FINDINGS 2026-11-08 "finances"): item 1's per-step accrual,
// the prize payout and match bonus formulas, and replayed spans whose user results are preset from the dumps.
// Needs PES_DATA (exe next to the data dir) and PES_PRIVATE; skips otherwise. Dumps are not in the repo.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/rating.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

static void unit() {
  using namespace pes::ml;
  // rating 87 -> ratio 1.0 with rank byte 9 (29 x 3 / 87); share = max(0.25, 0.9); level 2 -> x1.
  CHECK(prize_payout(20000, true, 9, 87, 2) == 18000);
  CHECK(prize_payout(10000, true, 9, 87, 2) == 9000);
  CHECK(prize_payout(35000, true, 9, 88, 2) == 31142);
  CHECK(prize_payout(5000, true, 9, 88, 2) == 4449);
  CHECK(prize_payout(80000, true, 9, 87, 2) + match_bonus(20000, true, 9, 87, 2) == 82000);
  CHECK(match_bonus(1500, true, 9, 87, 2) == 750);
  CHECK(prize_payout(1000, false, 0, 80, 2) == 250);  // no ranking entry: ratio 1, share 0.25
  CHECK(player_step_income(0, 100, 2) == 0 && step_income_to_item(3055) == 153 && step_income_to_item(3058) == 153);
}

struct Case { const char* tag; const char* a; const char* b; int prize, bonus; bool wage_exact; int tb_tol; };

int main() {
  unit();
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) {
    std::printf("PES_DATA / PES_PRIVATE not set: dump checks skipped\n");
    return fails ? 1 : 77;
  }
  const auto tab = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  if (!tab.complete()) { std::printf("tables incomplete\n"); return 1; }
  auto load = [&](const std::string& rel) { return slurp(std::string(priv) + "/" + rel); };
  auto rating_of_world = [&](const pes::ml::World& w) {
    std::vector<uint8_t> r;
    for (uint32_t i : w.user_team()->roster) {
      std::array<int32_t, pes::team::kGetters> g;
      std::copy_n(w.dev[i].f.begin(), g.size(), g.begin());
      r.push_back(uint8_t(pes::team::player_rating(g, tab.rating)));
    }
    return pes::team::team_rating(r);
  };

  // 1. Item 1's accrual: one step's gain from the squad as it stands equals the next dump's rise, wherever the month
  // did not turn between the dumps.
  {
    int ok = 0, n = 0;
    for (auto [pr, last] : {std::pair{44, 14}, {43, 40}, {42, 39}}) {
      for (int k = 1; k < last; ++k) {
        const auto A = load("probe" + std::to_string(pr) + "/edit" + std::to_string(pr) + "_" + std::to_string(k) + ".bin");
        const auto B = load("probe" + std::to_string(pr) + "/edit" + std::to_string(pr) + "_" + std::to_string(k + 1) + ".bin");
        if (A.empty() || B.empty()) continue;
        const auto w = pes::platform::load_ml_world(A), f = pes::platform::load_ml_world(B);
        if ((w.date >> 16 & 0xFF) != (f.date >> 16 & 0xFF)) continue;
        int64_t tot = 0;
        for (uint32_t i : f.user_team()->roster) tot += pes::ml::player_step_income(f.finance.fans, f.players[i].f13c, f.finance.level);
        const int got = pes::ml::step_income_to_item(int32_t(tot)), want = f.finance.items[1] - w.finance.items[1];
        ++n; ok += got == want;
        if (got != want) std::printf("  accrual probe %d %d->%d: model %d, game %d\n", pr, k, k + 1, got, want);
      }
    }
    std::printf("item 1 accrual per step: %d of %d equal\n", ok, n);
    CHECK(n >= 80 && ok == n);
  }

  // 2. Replayed spans with the user's results preset (the day driver skips user matches). Rating = the next dump's.
  const Case cases[] = {
      {"ICC 2nd place 20000 -> 18000", "probe44/edit44_7.bin", "probe44/edit44_8.bin", 20000, 0, true, 0},
      {"Super Cup win 35000 -> 31142", "probe44/edit44_10.bin", "probe44/edit44_11.bin", 35000, 0, true, 0},
      {"Super Cup loss 10000 -> 9000", "probe43/edit43_10.bin", "probe43/edit43_11.bin", 10000, 0, true, 0},
      {"English super cup 5000 -> 4449", "probe43/edit43_15.bin", "probe43/edit43_16.bin", 5000, 0, true, 0},
      {"CL group bonus 1500 -> 750", "probe43/edit43_34.bin", "probe43/edit43_35.bin", 0, 1500, true, 0},
      {"1 Sep settlement", "probe43/edit43_30.bin", "probe43/edit43_31.bin", 0, 0, true, 0},
      {"1 Aug settlement", "probe42/edit42_32.bin", "probe42/edit42_39.bin", 0, 0, true, 0},
      {"CL final 80000 + 20000 and 1 Jun", "probe40/edit40_1.bin", "probe40/edit40_2.bin", 80000, 20000, true, 2},
  };
  int ok = 0, n = 0;
  for (const Case& c : cases) {
    const auto A = load(c.a), B = load(c.b);
    if (A.empty() || B.empty()) continue;
    auto w = pes::platform::load_ml_world(A);
    const auto F = pes::platform::load_ml_world(B);
    pes::competition::Xorshift128 rng;
    rng.s = {123456789u, 362436069u, 521288629u, 88675123u};
    pes::ml::MlOptions opt;
    if (c.prize || c.bonus) pes::ml::credit_user_result(w, tab, c.prize, c.bonus, rating_of_world(F));
    for (int k = 0; k < 20 && pes::ml::day_number(w.date) < pes::ml::day_number(F.date); ++k) pes::ml::run_day(w, tab, rng, nullptr, opt);
    const bool good = w.finance.wage == F.finance.wage && std::abs(w.finance.transfer - F.finance.transfer) <= c.tb_tol &&
                      w.finance.items[1] == F.finance.items[1] && w.finance.items[2] == 0;
    std::printf("finance %s: wage %d (game %d), transfer %d (game %d), item1 %d (game %d)%s\n", c.tag, w.finance.wage, F.finance.wage,
                w.finance.transfer, F.finance.transfer, w.finance.items[1], F.finance.items[1], good ? "" : " DIFFERENT");
    ++n; ok += good;
  }
  CHECK(n == 8 && ok == n);
  return fails ? 1 : 0;
}
