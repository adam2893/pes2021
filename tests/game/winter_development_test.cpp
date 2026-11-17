// Is the 1 January step a second season development? Probe 51 dumps 1 (19 December 2022) and 2 (1 January 2023): every present record's 25
// abilities change by the season development's rule, which is deterministic up to one point per ability (x / 1000 truncated, plus or
// minus 1 on a draw at most |x mod 1000|, ML_Player_SeasonDevelop 0x1412DD510). The test checks, per record, that every ability of dump 2 lies
// in {v + d, v + d + sign(rem)} (clamped to 40..99) for the rule's d, with the age column from the age before the step or after it.
// Needs PES_DATA and PES_PRIVATE; skips otherwise. The draws themselves are not logged for this step.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "team/development.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

static std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// The rule's integer change and remainder for one ability (the same float steps as apply_season_development_exact).
static void rule(const pes::team::SeasonDevTables& t, size_t k, size_t col, uint32_t word, int v, int& delta, int& rem) {
  const int coef = t.coef[k][col];
  const float factor = float(coef < 0 ? (word >> 9 & 0xFF) : (word & 0x1FF)) / 100.0f;
  float keep = 1.0f;
  if (v >= 0x5A) { keep = 110.0f - float(v); keep = keep * 0.05f; }
  float x = factor * float(coef);
  x = x * keep;
  x = x * 0.5f;
  const int scaled = int(x);
  delta = scaled / 1000;
  rem = scaled % 1000;
}

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto tab = pes::platform::read_season_dev_tables(std::string(data) + "/../PES2021.exe");
  CHECK(tab.complete());
  const std::string dir = std::string(priv) + "/probe51/";
  const auto ra = slurp(dir + "edit51_1.bin"), rb = slurp(dir + "edit51_2.bin");
  if (ra.empty() || rb.empty()) { std::printf("probe 51 dumps missing: skipped\n"); return 77; }
  const pes::ml::World A = pes::platform::load_ml_world(ra), B = pes::platform::load_ml_world(rb);
  CHECK(A.players.size() == B.players.size());
  std::vector<uint8_t> user(A.players.size(), 0);
  for (const auto& tm : A.teams) if (tm.user) { for (uint32_t i : tm.roster) user[i] = 1; break; }

  // [hypothesis: 0 age before the step, 1 age after] -> records that fit every ability, among those the rule applies to (not flagged for retirement)
  long fit[2] = {0, 0}, total = 0, flag_total = 0, flag_fit = 0, user_n = 0, user_same = 0;
  for (size_t i = 0; i < A.players.size(); ++i) {
    if (!A.dev[i].present) continue;
    const auto& pa = A.players[i];
    const int state = int(pa.w13c & 0xF);
    bool same = true;
    for (int id = 0xE; id <= 0x27; ++id) if (id != 0x20 && A.dev[i].f[size_t(id)] != B.dev[i].f[size_t(id)]) same = false;
    if (user[i]) { ++user_n; user_same += same; continue; }
    if (state >= 3 && state <= 6) continue;  // youth pool, left a club, the states the summer rule skips
    const bool flagged = pa.w13c >> 26 & 1;
    bool ok[2] = {true, true};
    for (int h = 0; h < 2; ++h) {
      const int adj_age = pa.age + h - pa.age_adj;
      const size_t col = adj_age <= 14 ? 0 : adj_age >= 41 ? 25 : size_t(adj_age - 15);
      for (size_t k = 0; k < size_t(pes::team::kDevAbilities) && ok[h]; ++k) {
        const int id = tab.ids[k];
        if (A.dev[i].f[0xD] == 0 && (id == 0x10 || (id >= 0x1C && id <= 0x1F))) continue;
        const int v = A.dev[i].f[size_t(id)], nv = B.dev[i].f[size_t(id)];
        int d, rem;
        rule(tab, k, col, pa.growth, v, d, rem);
        const int lo = std::clamp(v + d, 40, 99), hi = std::clamp(v + d + (rem < 0 ? -1 : rem > 0 ? 1 : 0), 40, 99);
        if (nv < std::min(lo, hi) || nv > std::max(lo, hi)) ok[h] = false;
      }
    }
    if (flagged) { ++flag_total; flag_fit += ok[1]; continue; }
    ++total;
    fit[0] += ok[0]; fit[1] += ok[1];
  }
  std::printf("records the rule applies to %ld: every ability in the rule's two outcomes with the age before the step %ld, after it %ld\n", total, fit[0], fit[1]);
  std::printf("records flagged for retirement (bit 26) at 19 December: %ld, fit with the age after %ld; user club: %ld, unchanged %ld\n", flag_total, flag_fit, user_n, user_same);
  CHECK(total > 15000);
  CHECK(fit[1] * 100 >= total * 99);  // the age after the ageing
  CHECK(fit[0] * 100 < total * 90);   // the age before it does not fit
  CHECK(flag_total > 400 && flag_fit * 100 < flag_total * 10);  // the flagged players follow another rule
  return fails ? 1 : 0;
}
