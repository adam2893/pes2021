// The players' bonus clauses against the pending expense EditData +0x16EF2B4 of probes 51 and 114 (private-reference). The clauses are not in the
// captures (heap); the amounts show one player's: 564 for each match he plays, 451 more for each in which he scores, however often. Between two dumps of one
// month the expense must grow by what pay_bonus_clauses books for the user's matches in between, day by day, and by nothing on other days.
// The user club won all of these matches, so they do not tell the appearance clause from the win clause: ml_finance_test covers the conditions.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/date.h"
#include "ml/ml_day.h"
#include "pc/editdata.h"

namespace {
struct Pair { const char *first, *second; int payments; };
constexpr Pair kPairs[] = {
    {"probe114/out/edit114_20230628.bin", "probe114/out/edit114_20230629.bin", 0},
    {"probe114/out/edit114_20230629.bin", "probe114/out/edit114_20230630.bin", 1},
    {"probe114/out/edit114_20230802.bin", "probe114/out/edit114_20230804.bin", 1},
    {"probe114/out/edit114_20230804.bin", "probe114/out/edit114_20230805.bin", 0},
    {"probe114/out/edit114_20230805.bin", "probe114/out/edit114_20230807.bin", 1},
    {"probe114/out/edit114_20230807.bin", "probe114/out/edit114_20230808.bin", 0},
    {"probe114/out/edit114_20231229.bin", "probe114/out/edit114_20231230.bin", 0},
    {"probe114/out/edit114_20231230.bin", "probe114/out/edit114_20231231.bin", 1},
    {"probe51/edit51_4.bin", "probe51/edit51_5.bin", 2},
    {"probe51/edit51_5.bin", "probe51/edit51_6.bin", 2},
    {"probe51/edit51_6.bin", "probe51/edit51_7.bin", 1},
    {"probe51/edit51_9.bin", "probe51/edit51_10.bin", 2},
    {"probe51/edit51_10.bin", "probe51/edit51_11.bin", 1},
    {"probe51/edit51_11.bin", "probe51/edit51_12.bin", 1},
};
constexpr uint32_t kPlayer = 303;
}  // namespace

int main() {
  const char* priv = std::getenv("PES_PRIVATE");
  if (!priv) { std::printf("skipped: PES_PRIVATE not set\n"); return 77; }
  const auto load = [&](const char* name) {
    std::ifstream f(std::string(priv) + "/" + name, std::ios::binary);
    const std::vector<uint8_t> e{std::istreambuf_iterator<char>(f), {}};
    return e.empty() ? pes::ml::World{} : pes::platform::load_ml_world(e);
  };
  int failures = 0, payments = 0;
  for (const Pair& c : kPairs) {
    const pes::ml::World a = load(c.first);
    pes::ml::World b = load(c.second);
    if (a.players.empty() || b.players.empty()) { std::printf("FAIL: %s or %s missing\n", c.first, c.second); ++failures; continue; }
    const int32_t want = b.finance.expense;
    b.finance.expense = a.finance.expense;
    pes::ml::Contract contract;
    contract.status = 5;
    contract.subject = kPlayer;
    contract.options[pes::ml::kOptionAppearance] = 564;
    contract.options[pes::ml::kOptionGoal] = 451;
    b.deals.station.contracts = {contract};
    std::vector<std::string> issues;
    int paid = 0;
    for (uint32_t d = a.date; d != b.date; d = pes::ml::date_from_day_number(pes::ml::day_number(d) + 1)) {
      const int32_t before = b.finance.expense;
      pes::ml::pay_bonus_clauses(b, d, &issues);
      paid += b.finance.expense != before;
    }
    payments += paid;
    if (b.finance.expense != want || paid != c.payments || !issues.empty()) {
      std::printf("FAIL: %s to %s: expense %d, game %d, payments %d\n", c.first, c.second, b.finance.expense, want, paid);
      ++failures;
    }
  }
  std::printf("bonus_clauses_probe: %d payments, %d failures\n", payments, failures);
  return failures == 0 && payments == 13 ? 0 : 1;
}
