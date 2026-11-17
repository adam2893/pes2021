#include "team/development.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace pes::team {
namespace {
// Probes 42 (30 June -> 1 July 2021) and 47 (30 June -> 1 July 2022) pooled (behavioural; ml_consistency with PES_DEVFIT=1
// prints the counts): per ability, the share of players whose
// ability went up / down by 1 (percent), by age band, over the 16,000 non-retiring present records. Outfield bands by
// age: 16-17, 18..30 singly, 31-32, 33-35, 36+; goalkeepers (registered position 0): 16-21, 22-26, 27-30, 31-34, 35+.
// Columns: Player_GetField order 0x0E..0x1F, 0x21..0x27. The game's draws are not logged; each ability is an independent draw.
constexpr uint8_t kOutUp[][25] = {
  {50, 55, 0, 27, 41, 40, 59, 58, 53, 53, 46, 45, 55, 57, 0, 0, 0, 0, 40, 55, 55, 60, 27, 55, 67},
  {63, 63, 0, 25, 47, 52, 63, 69, 63, 57, 54, 57, 66, 59, 0, 0, 0, 0, 44, 62, 71, 69, 34, 62, 75},
  {70, 70, 0, 31, 49, 51, 69, 69, 71, 63, 52, 59, 70, 69, 0, 0, 0, 0, 44, 67, 69, 75, 37, 69, 83},
  {73, 59, 0, 37, 49, 49, 72, 71, 73, 68, 56, 59, 74, 74, 0, 0, 0, 0, 51, 73, 72, 77, 34, 74, 86},
  {75, 59, 0, 32, 49, 51, 69, 57, 59, 66, 59, 60, 72, 60, 0, 0, 0, 0, 44, 71, 74, 67, 35, 73, 88},
  {74, 58, 0, 29, 40, 38, 59, 38, 39, 70, 58, 61, 54, 51, 0, 0, 0, 0, 30, 37, 36, 54, 24, 48, 61},
  {60, 60, 0, 13, 31, 29, 55, 29, 27, 68, 55, 56, 47, 48, 0, 0, 0, 0, 16, 36, 35, 45, 21, 32, 45},
  {45, 61, 0, 13, 22, 24, 53, 22, 23, 69, 45, 48, 33, 39, 0, 0, 0, 0, 1, 32, 30, 38, 2, 16, 19},
  {29, 58, 0, 8, 15, 16, 35, 19, 18, 62, 43, 44, 23, 30, 0, 0, 0, 0, 0, 27, 30, 35, 1, 2, 2},
  {3, 41, 0, 1, 13, 14, 3, 8, 8, 8, 27, 27, 17, 24, 0, 0, 0, 0, 0, 14, 16, 23, 0, 1, 1},
  {1, 3, 0, 0, 1, 2, 1, 1, 1, 5, 23, 21, 2, 14, 0, 0, 0, 0, 0, 7, 8, 13, 0, 0, 0},
  {1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 3, 2, 0, 2, 0, 0, 0, 0, 0, 1, 1, 2, 0, 0, 0},
  {0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};
constexpr uint8_t kOutDown[][25] = {
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {1, 1, 0, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 2},
  {1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 1, 1, 0, 1, 1},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 0, 0, 0, 3, 0, 0},
  {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 12, 0, 0, 0, 11, 0, 0},
  {2, 2, 0, 5, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 50, 0, 0, 0, 38, 2, 3},
  {13, 14, 0, 10, 3, 2, 11, 1, 1, 4, 1, 1, 1, 2, 0, 0, 0, 0, 51, 4, 4, 0, 43, 13, 11},
  {25, 19, 0, 27, 8, 8, 26, 9, 7, 21, 8, 8, 7, 15, 0, 0, 0, 0, 52, 20, 20, 5, 51, 17, 48},
  {26, 25, 0, 24, 24, 24, 28, 20, 9, 21, 13, 12, 9, 16, 0, 0, 0, 0, 53, 29, 27, 37, 54, 19, 53},
  {31, 32, 0, 29, 25, 24, 30, 26, 11, 20, 20, 22, 14, 16, 0, 0, 0, 0, 59, 37, 37, 43, 53, 32, 62},
  {38, 34, 0, 42, 34, 34, 33, 32, 18, 31, 38, 37, 27, 23, 0, 0, 0, 0, 59, 41, 42, 57, 56, 41, 63},
  {42, 41, 0, 53, 43, 42, 34, 36, 32, 41, 56, 57, 37, 27, 0, 0, 0, 0, 68, 53, 52, 63, 62, 50, 70},
  {40, 39, 0, 51, 40, 41, 34, 36, 30, 42, 59, 56, 40, 26, 0, 0, 0, 0, 65, 51, 51, 61, 59, 50, 67},
};
constexpr uint8_t kGkUp[][25] = {
  {70, 59, 69, 30, 48, 47, 68, 61, 61, 65, 57, 50, 66, 65, 69, 68, 68, 65, 46, 69, 68, 67, 36, 68, 79},
  {43, 59, 43, 14, 25, 24, 44, 24, 24, 60, 48, 48, 36, 39, 59, 44, 32, 57, 9, 30, 30, 40, 10, 19, 24},
  {0, 1, 3, 0, 0, 0, 0, 0, 1, 1, 8, 6, 0, 4, 4, 6, 3, 5, 0, 2, 2, 5, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
  {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
};
constexpr uint8_t kGkDown[][25] = {
  {1, 1, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 1, 1, 1, 0, 1, 1},
  {0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 13, 0, 0, 0, 9, 0, 0},
  {16, 23, 2, 21, 15, 14, 11, 12, 7, 15, 10, 9, 6, 12, 6, 3, 3, 10, 52, 19, 19, 20, 51, 18, 43},
  {25, 36, 13, 41, 38, 39, 18, 33, 25, 33, 45, 40, 29, 26, 33, 30, 31, 36, 61, 45, 42, 58, 57, 48, 66},
  {19, 37, 9, 50, 40, 40, 22, 38, 31, 39, 52, 58, 38, 21, 36, 34, 29, 35, 67, 49, 51, 66, 58, 52, 61},
};
constexpr int kOutBand[] = {0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 14, 15, 15, 15};  // age 16..35, 36+ = 16
constexpr int kGkBand[] = {0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4};  // age 16..35, 36+ = 4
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
  const int k = std::clamp(p.age, 16, 36) - 16;
  const bool gk = p.regpos == 0;
  const uint8_t* up = gk ? kGkUp[kGkBand[std::min(k, 19)]] : kOutUp[k >= 20 ? 16 : kOutBand[k]];
  const uint8_t* dn = gk ? kGkDown[kGkBand[std::min(k, 19)]] : kOutDown[k >= 20 ? 16 : kOutBand[k]];
  for (int i = 0; i < kDevAbilities; ++i) {
    if (!active(p.regpos, i)) continue;
    const int u = int(rng.below(100));
    int& v = p.ability[size_t(i)];
    if (u < up[i]) v = std::min(v + 1, 99);
    else if (u < up[i] + dn[i]) v = std::max(v - 1, 40);
  }
}

int dev_ability_index(int id) { return id >= 0xE && id <= 0x1F ? id - 0xE : id >= 0x21 && id <= 0x27 ? id - 0xF : -1; }

void apply_season_development_exact(DevPlayer& p, const SeasonDevTables& t, int age_adj, uint32_t growth_word, bool gk_skills,
                                    competition::Xorshift128& rng) {
  const int adj_age = p.age - age_adj;
  const size_t col = adj_age <= 14 ? 0 : adj_age >= 41 ? 25 : size_t(adj_age - 15);
  for (size_t k = 0; k < size_t(kDevAbilities); ++k) {
    const int id = t.ids[k];
    if (!gk_skills && (id == 0x10 || (id >= 0x1C && id <= 0x1F))) continue;
    const int idx = dev_ability_index(id);
    if (idx < 0) continue;
    int& v = p.ability[size_t(idx)];
    const int coef = t.coef[k][col];
    const float factor = float(coef < 0 ? (growth_word >> 9 & 0xFF) : (growth_word & 0x1FF)) / 100.0f;
    float keep = 1.0f;
    if (v >= 0x5A) { keep = 110.0f - float(v); keep = keep * 0.05f; }
    float x = factor * float(coef);  // separate statements: no fused multiply-add, the game rounds each step to float
    x = x * keep;
    x = x * 0.5f;
    const int scaled = int(x);
    int delta = scaled / 1000;
    const int rem = scaled % 1000;
    if (int(rng.below(1000)) <= std::abs(rem)) delta += rem < 0 ? -1 : 1;
    const uint32_t nv = uint32_t(v + delta);  // the game's unsigned compare: below 0 wraps to 99
    v = nv < 100 ? std::max(int(nv), 40) : 99;
  }
}

bool retires(int age, competition::Xorshift128& rng, double scale) {
  if (age < 27) return false;
  const int k = std::min(age - 27, int(std::size(kRetire)) - 1);
  return double(rng.below(1000)) < double(kRetire[k]) * scale;
}

double RetireScale::weight(int age, int rating) {
  const double k = 0.5 * std::exp(-0.231 * (std::min(age, 45) - 28));
  return std::exp(-k * std::max(0.0, rating - 70.5));
}
void RetireScale::add(int age, int rating) {
  const size_t a = size_t(std::clamp(age, 0, 45));
  sum_[a] += weight(age, rating);
  ++n_[a];
}
double RetireScale::of(int age, int rating) const {
  const size_t a = size_t(std::clamp(age, 0, 45));
  return n_[a] ? weight(age, rating) / (sum_[a] / n_[a]) : 1.0;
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
