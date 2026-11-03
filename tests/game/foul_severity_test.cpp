#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include "referee/foul_severity.h"

using namespace pes::referee;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)
#define SEV(s, t, want) CHECK(score_to_severity(s, t) == (want))

int main(int argc, char** argv) {
  const RefereeRules r;
  const FoulThresholds n = foul_thresholds(false, r), z = foul_thresholds(true, r);
  CHECK(n.t1 == 40 && n.t2 == 80 && n.t3 == 110);
  CHECK(z.t1 == 60 && z.t2 == 80 && z.t3 == 110);

  // Full sweep against a range table written from the rules for {40,80,110}.
  for (int s = 0; s < 256; ++s) {
    int want = s < 40 ? 0 : s <= 60 ? 1 : s < 80 ? 2 : s < 110 ? 3 : 4;
    if (score_to_severity(static_cast<uint8_t>(s), n) != want) { std::printf("FAIL sweep %d\n", s); ++fails; }
  }
  SEV(39, n, 0); SEV(40, n, 1); SEV(60, n, 1); SEV(61, n, 2);
  SEV(79, n, 2); SEV(80, n, 3); SEV(109, n, 3); SEV(110, n, 4); SEV(255, n, 4);

  // {60,80,110}: mid 70.
  SEV(59, z, 0); SEV(60, z, 1); SEV(70, z, 1); SEV(71, z, 2); SEV(79, z, 2); SEV(80, z, 3);

  // Degenerate t1==t2: middle band empty.
  const FoulThresholds d{50, 50, 100};
  SEV(49, d, 0); SEV(50, d, 3); SEV(99, d, 3); SEV(100, d, 4);

  // Replay: fouls captured in the game (P1). Bit 11 of the ClassifyFoulZone result selects the pair.
  if (argc > 1) {
    std::ifstream f(argv[1]);
    CHECK(f.good());
    int cases = 0;
    for (std::string line; std::getline(f, line);) {
      if (line.empty() || line[0] == '#') continue;
      std::istringstream in(line);
      std::string eax; double x, y; int t1, t2, t3;
      in >> eax >> x >> y >> t1 >> t2 >> t3;
      const FoulThresholds got = foul_thresholds((std::stoul(eax, nullptr, 16) >> 11) & 1, r);
      CHECK(got.t1 == t1 && got.t2 == t2 && got.t3 == t3);
      ++cases;
    }
    CHECK(cases > 0);
  }

  std::printf(fails ? "%d failure(s)\n" : "all passed\n", fails);
  return fails != 0;
}
