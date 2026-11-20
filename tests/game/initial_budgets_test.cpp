// ml::initial_budgets against the starting budgets of the three probe 52 careers (2026-11-20, private-reference/probe52/:
// the squad arrays are the ones logged after the two sorts in Finance_InitBudgets; the budgets are EditData +0x16ECBF4 and
// +0x16ECC08 in the creation dumps), plus cases for branches no probe reached, derived from the code (FINDINGS 2026-11-20).
#include <algorithm>
#include <cstdio>
#include <vector>

#include "ml/initial_budgets.h"

using pes::ml::initial_budgets;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

// Finance_BudgetLevelFactor, file values (the probe careers all use level 2).
static const float kFactor[5] = {0.5f, 0.7f, 1.0f, 5.0f, 20.0f};

int main() {
  // Arsenal, runs 1 and 2 (identical inputs): preset +0x644 = 1,118,233, tier 2, level 2.
  const std::vector<uint32_t> ars_values = {560000, 520000, 480000, 405000, 360000, 320000, 280000, 250000, 240000, 225000, 200000,
                                            200000, 200000, 175000, 160000, 160000, 145000, 145000, 145000, 125000, 120000, 120000,
                                            110000, 95000,  50000,  28000,  27000,  8881,   6559,   5742,   2500};
  const std::vector<uint32_t> ars_wages = {122578, 69540, 41644, 41113, 40753, 40639, 39787, 37983, 36378, 33846, 31159,
                                           28799,  28399, 28079, 27599, 20689, 20595, 17706, 17706, 14825, 12881, 11953,
                                           11953,  11953, 11953, 11322, 5068,  2936,  988,   921,   889};
  // Vasco da Gama, run 3: no preset (+0x644 = 0), tier 8, level 2.
  const std::vector<uint32_t> vas_values = {45000, 26000, 18000, 17000, 13000, 13000, 10000, 8000, 7500, 7250, 6750, 6750, 6500, 6500, 5250,
                                            4819,  4750,  4750,  4750,  4749,  4000,  3500,  3250, 2500, 2500, 2500, 1000, 1000, 500,  500};
  const std::vector<uint32_t> vas_wages = {11440, 11440, 9571, 9571, 7747, 5833, 5833, 5833, 5173, 5173, 4516, 4516, 4516, 3863, 3863,
                                           3863,  2963,  2167, 1773, 1623, 534,  534,  534,  524,  524,  515,  505,  505,  495,  222};

  auto ars = initial_budgets(ars_values, ars_wages, 1118233, 2, kFactor[2]);
  std::printf("Arsenal: transfer %d wage %d (probe 1,118,233 / 876,989)\n", ars.transfer, ars.wage);
  CHECK(ars.transfer == 1118233);
  CHECK(ars.wage == 876989);
  auto vas = initial_budgets(vas_values, vas_wages, 0, 8, kFactor[2]);
  std::printf("Vasco da Gama: transfer %d wage %d (probe 25,164 / 120,664)\n", vas.transfer, vas.wage);
  CHECK(vas.transfer == 25164);
  CHECK(vas.wage == 120664);

  // The squad arrives in squad order, not sorted: the function sorts (largest first) itself.
  auto rv = vas_values, rw = vas_wages;
  std::reverse(rv.begin(), rv.end());
  std::rotate(rw.begin(), rw.begin() + 7, rw.end());
  auto vas2 = initial_budgets(rv, rw, 0, 8, kFactor[2]);
  CHECK(vas2.transfer == 25164 && vas2.wage == 120664);

  // Branches no probe reached (from the code of Finance_InitBudgets):
  // the preset is still scaled by the level factor in single precision, then truncated (559,116.5 -> 559,116;
  // 1,118,233 * 0.7f = 782,763.06).
  CHECK(initial_budgets(ars_values, ars_wages, 1118233, 2, kFactor[0]).transfer == 559116);
  CHECK(initial_budgets(ars_values, ars_wages, 1118233, 2, kFactor[1]).transfer == 782763);
  // the clamp to 99,999,999.
  CHECK(initial_budgets(ars_values, ars_wages, 1118233, 2, kFactor[4]).transfer == 22364660);
  CHECK(initial_budgets(ars_values, ars_wages, 90000000, 2, kFactor[4]).transfer == 99999999);
  // no squad value and no preset: 10,000.
  CHECK(initial_budgets(std::vector<uint32_t>(20, 0), ars_wages, 0, 2, kFactor[2]).transfer == 10000);
  // the integer mean: 2 * (sum / 16), not 2 * sum / 16 (sum 17 + 15 * 1 = 32 -> 4; 33 -> still 4).
  std::vector<uint32_t> small(16, 1);
  small[0] = 17;
  CHECK(initial_budgets(small, {}, 0, 0, 1.0f).transfer == 4);
  small[0] = 18;
  CHECK(initial_budgets(small, {}, 0, 0, 1.0f).transfer == 4);
  // tier 0: no tier term, wage = sum + top-16 mean * factor (all 16 wages 1,600 -> mean 1,600).
  CHECK(initial_budgets(small, std::vector<uint32_t>(16, 1600), 0, 0, 1.0f).wage == 16 * 1600 + 1600);
  // tier 15: 1 - 1.5 + 0.5 = 0, so the wage budget is the wage sum.
  CHECK(initial_budgets(small, std::vector<uint32_t>(16, 1600), 0, 15, 1.0f).wage == 16 * 1600);
  // only the 16 largest wages enter the mean; all wages enter the sum.
  std::vector<uint32_t> w17(16, 1600);
  w17.push_back(1);
  CHECK(initial_budgets(small, w17, 0, 0, 1.0f).wage == 16 * 1600 + 1 + 1600);

  return fails ? 1 : 0;
}
