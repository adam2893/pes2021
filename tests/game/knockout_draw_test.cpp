// Knockout pairing: replays the 4 captured draws (probes 24 and 28) and a synthetic conflict case.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

#include "competition/knockout_draw.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
using pes::competition::KnockoutTeam;

static void replay() {
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/kopair_2026-11-06.txt");
  CHECK(f.good());
  std::vector<KnockoutTeam> a, b;
  std::string line, probe;
  int reg = 0, draws = 0, ok = 0;
  while (std::getline(f, line)) {
    if (line.empty() || line[0] == '#') continue;
    std::istringstream is(line);
    std::string tag;
    is >> tag;
    if (tag == "DRAW") { is >> probe >> reg; a.clear(); b.clear(); }
    else if (tag == "A" || tag == "B") {
      std::string h, g, c, l;
      is >> h >> g >> c >> l;
      KnockoutTeam t{uint32_t(std::stoul(h, nullptr, 16)), uint32_t(std::stoul(g, nullptr, 16)),
                     uint16_t(std::stoul(c, nullptr, 16)), uint16_t(std::stoul(l, nullptr, 16))};
      (tag == "A" ? a : b).push_back(t);
    } else if (tag == "OUT") {
      std::vector<uint32_t> want;
      std::string h;
      while (is >> h) want.push_back(uint32_t(std::stoul(h, nullptr, 16)));
      const auto got = pes::competition::pair_knockout(a, b);
      const bool good = got && *got == want;
      ++draws;
      ok += good;
      std::printf("probe %s reg %d: %s\n", probe.c_str(), reg, good ? "match" : "MISMATCH");
    }
  }
  CHECK(draws == 4 && ok == 4);
}

static void unit() {
  // Two groups, same league everywhere except one: winners {w0 g0 L1, w1 g1 L2}, runners-up {r0 g0 L2, r1 g1 L1}.
  // Group rule bans w0-r0 and w1-r1, league rule bans w0-r1 and w1-r0: nothing fits, the forced branch pairs.
  std::vector<KnockoutTeam> a = {{1, 0, 0xFFFF, 1}, {2, 1, 0xFFFF, 2}}, b = {{3, 0, 0xFFFF, 2}, {4, 1, 0xFFFF, 1}};
  const auto out = pes::competition::pair_knockout(a, b);
  CHECK(out && out->size() == 4 && (*out)[0] == 1 && (*out)[2] == 2);
  // Different-size lists fail as in the game.
  CHECK(!pes::competition::pair_knockout(a, {b[0]}));
}

int main() {
  unit();
  replay();
  std::printf(fails ? "FAILED\n" : "knockout_draw ok\n");
  return fails ? 1 : 0;
}
