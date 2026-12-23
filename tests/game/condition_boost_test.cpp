// argv[1] = tests/behaviour/competition/boost_run39_2026-11-07.txt
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include "team/condition_boost.h"

using namespace pes::team;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

int main(int argc, char** argv) {
  std::ifstream f(argc > 1 ? argv[1] : "");
  if (!f.good()) { std::printf("FAIL cannot open fixture\n"); return 1; }
  std::vector<BoostPlayer> in;
  std::vector<int> out;
  pes::competition::Xorshift128 seed;
  bool derby = false;
  std::string line;
  while (std::getline(f, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream is(line);
    if (line.compare(0, 5, "state") == 0) {
      std::string tag, dtag;
      is >> tag >> std::hex >> seed.s[0] >> seed.s[1] >> seed.s[2] >> seed.s[3] >> dtag >> std::dec >> derby;
      continue;
    }
    BoostPlayer p; int d6, t10, t14, xi, lo;
    is >> p.phase_class >> d6 >> t10 >> t14 >> p.bucket >> xi >> p.level >> lo;
    p.devcat6 = d6; p.trait10 = t10; p.trait14 = t14; p.in_xi = xi;
    in.push_back(p); out.push_back(lo);
  }
  CHECK(in.size() == 39, "players %zu", in.size());

  auto run = [&](std::vector<BoostPlayer> sq, bool mutate) {
    auto rng = seed;
    if (mutate) rng.s[0] ^= 1u;  // stands in for a missing/misordered draw: different shuffles
    int n = apply_condition_boost(sq, derby, rng);
    int ok = 0;
    for (size_t i = 0; i < sq.size(); ++i) ok += sq[i].level == out[i];
    return std::pair<int, int>{n, ok};
  };
  auto [n, ok] = run(in, false);
  CHECK(n == 11, "N %d", n);
  CHECK(ok == 39, "levels equal %d of 39", ok);
  auto [n2, ok2] = run(in, true);
  CHECK(ok2 != 39, "mutated state still matches (test insensitive) N %d", n2);
  // A trait-10 player's level sets the number of raises (the draws are the emulated game's: spec_condition_boost.py).
  for (const auto& [level, raises] : {std::pair{0, 0}, {1, 2}, {2, 11}}) {
    auto led = in;
    led[0].trait10 = true;
    led[0].level = level;
    CHECK(run(led, false).first == raises, "trait 10 at level %d: %d raises", level, run(led, false).first);
  }
  // Raises the first eleven cannot take are lost: eleven candidates at the top level and a trait-10 player among them give 12 raises, 5 of them
  // for the first eleven; the other eleven players get 7.
  std::vector<BoostPlayer> full(22);
  for (size_t k = 0; k < 11; ++k) full[k] = {.phase_class = 2, .devcat6 = true, .trait10 = k == 0, .bucket = 1, .in_xi = true, .level = 4};
  auto r = seed;
  CHECK(apply_condition_boost(full, false, r) == 12, "raises granted");
  int raised = 0;
  for (size_t k = 11; k < 22; ++k) raised += full[k].level;
  CHECK(raised == 7, "raised %d", raised);
  // A poor match of a trait-6 player costs one draw less than the players rated below him, and changes no level.
  auto poor = in;
  for (size_t k = 0; k < poor.size(); ++k) poor[k].rating = int(k);
  poor[10].poor_last_match = true;
  auto a = seed, b = seed;
  auto plain = in;
  apply_condition_boost(poor, derby, a);
  apply_condition_boost(plain, derby, b);
  for (int k = 0; k < 9; ++k) b.next();
  CHECK(a.s == b.s, "trait 6 draws");
  for (size_t k = 0; k < in.size(); ++k) CHECK(poor[k].level == plain[k].level, "trait 6 changed level %zu", k);
  std::printf("N %d, levels %d/39, mutated %d/39\n", n, ok, ok2);
  return fails ? 1 : 0;
}
