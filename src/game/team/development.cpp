#include "team/development.h"
#include <algorithm>
#include <cmath>

namespace pes::team {
namespace {
// Probe 42 (behavioural): mean and sd of the 25-ability delta sum by age 16..39 (older use the last row).
constexpr double kMean[] = {5, 12, 13.3, 13.4, 13.5, 12.6, 10, 8.4, 6.5, 4.9, 1.6, -0.8, -3.9, -5.1, -6.3, -7.4,
                            -8.5, -9.7, -9.8, -9.8, -9.8, -10.2, -9.2, -9.4};
constexpr double kSd[] = {3, 2.9, 3.2, 3.2, 2.8, 3.8, 2.8, 2.7, 2.5, 2.3, 2.2, 2.2, 2.3, 2.2, 2.3, 2.2,
                          2.2, 2.4, 2.3, 2.1, 2.2, 2.4, 2.0, 2.6};
// Goalkeepers (regpos 0) run about +4.5 at 20, +2.6 at 25, -0.5 at 30, -0.7 at 35 above outfield.
constexpr double kGkBonus[] = {4.5, 2.6, -0.5, -0.7};  // at ages 20, 25, 30, 35; linear between, flat outside
// Retirement per mille by age (ages under 27 never retire; 39+ share the last value).
constexpr int kRetire[] = {14, 25, 45, 58, 90, 100, 130, 130, 160, 170, 170, 200, 300, 350};  // ages 27..40
// Regen regpos counts (R rows, 693 retirees) for regpos 0..12.
constexpr int kRegPos[] = {122, 142, 41, 64, 54, 65, 19, 14, 35, 25, 13, 8, 91};
// Regen ability means: goalkeeper, outfield (outfield abilities 2, 14..17 stay 40).
constexpr int kGkMean[] = {44, 50, 67, 53, 52, 47, 44, 53, 55, 58, 46, 49, 47, 46, 66, 67, 71, 67, 67, 75, 58, 71, 67, 74, 58};
constexpr int kOutMean[] = {58, 56, 40, 68, 67, 64, 56, 64, 62, 61, 59, 63, 55, 58, 40, 40, 40, 40, 75, 68, 62, 66, 75, 67, 70};

double gauss(competition::Xorshift128& rng) {  // Irwin-Hall of 12 uniforms
  double s = 0;
  for (int i = 0; i < 12; ++i) s += rng.below(10000) / 10000.0;
  return s - 6.0;
}
bool active(int regpos, int i) { return regpos == 0 || !(i == 2 || (i >= 14 && i <= 17)); }
}  // namespace

void apply_season_development(DevPlayer& p, competition::Xorshift128& rng) {
  const int a = std::clamp(p.age, 16, 39) - 16;
  double mean = kMean[a];
  if (p.regpos == 0) {
    const int age = std::clamp(p.age, 20, 35);
    const double t = (age - 20) / 5.0;
    const int k = std::min(int(t), 2);
    mean += kGkBonus[k] + (kGkBonus[k + 1] - kGkBonus[k]) * (t - k);
  }
  int idx[kDevAbilities], n = 0;
  for (int i = 0; i < kDevAbilities; ++i) if (active(p.regpos, i)) idx[n++] = i;
  const int sum = std::clamp(int(std::lround(mean + kSd[a] * gauss(rng))), -n, n);
  const int step = sum < 0 ? -1 : 1;
  for (int c = 0; c < std::abs(sum); ++c) {  // distinct abilities, partial Fisher-Yates
    const int j = c + int(rng.below(uint32_t(n - c)));
    std::swap(idx[c], idx[j]);
    int& v = p.ability[size_t(idx[c])];
    v = std::clamp(v + step, 40, 99);
  }
}

bool retires(int age, competition::Xorshift128& rng) {
  if (age < 27) return false;
  const int k = std::min(age - 27, int(std::size(kRetire)) - 1);
  return int(rng.below(1000)) < kRetire[k];
}

DevPlayer make_regen(competition::Xorshift128& rng) {
  DevPlayer p;
  p.age = 16;
  uint32_t r = rng.below(693);
  while (r >= uint32_t(kRegPos[p.regpos])) { r -= uint32_t(kRegPos[p.regpos]); ++p.regpos; }
  const int* mean = p.regpos == 0 ? kGkMean : kOutMean;
  for (int i = 0; i < kDevAbilities; ++i)
    p.ability[size_t(i)] = active(p.regpos, i)
        ? std::clamp(int(std::lround(mean[i] + (p.regpos == 0 ? 6.0 : 7.0) * gauss(rng))), 40, 99) : 40;
  return p;
}

}  // namespace pes::team
