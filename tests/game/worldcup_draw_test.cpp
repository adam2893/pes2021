// Competition_WorldCup_Draw port: pot shape on a synthetic field (the captured draws are checked in ml_consistency_test).
#include <cstdio>
#include <set>

#include "competition/worldcup_draw.h"

using namespace pes::competition;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  // 16 Europeans (ids 100..115, rank = 115 - id), 4 + 4 from the 2nd and 3rd lists, 3 + 5 from the 4th and 5th.
  std::array<std::vector<uint32_t>, 5> confed;
  std::vector<uint32_t> in;
  for (uint32_t i = 0; i < 16; ++i) confed[0].push_back(100 + i);
  for (uint32_t i = 0; i < 4; ++i) { confed[1].push_back(200 + i); confed[2].push_back(210 + i); }
  for (uint32_t i = 0; i < 3; ++i) confed[3].push_back(300 + i);
  for (uint32_t i = 0; i < 5; ++i) confed[4].push_back(310 + i);
  for (const auto& c : confed) in.insert(in.end(), c.begin(), c.end());
  Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  const auto key = [](uint32_t h) -> uint32_t { return h >= 100 && h < 116 ? 115 - h : 0xFFFFFFFFu; };  // rank 0 = 115 ...
  const auto out = draw_world_cup(in, confed, key, rng);
  CHECK(out.size() == 32);
  std::set<uint32_t> all(out.begin(), out.end());
  CHECK(all.size() == 32);
  for (size_t g = 0; g < 8; ++g) {
    CHECK(out[4 * g] >= 108 && out[4 * g] < 116);                       // pot 0: the 8 best Europeans
    CHECK(out[4 * g + 1] >= 100 && out[4 * g + 1] < 108);               // pot 1
    CHECK(out[4 * g + 2] >= 200 && out[4 * g + 2] < 214);               // pot 2: lists 2 and 3
    CHECK(out[4 * g + 3] >= 300 && out[4 * g + 3] < 315);               // pot 3: lists 4 and 5
  }
  // Unequal pots (one Asian less): the game drains the pots from their ends, every club still comes out once.
  confed[4].pop_back();
  in.pop_back();
  rng.s = {1, 2, 3, 4};
  const auto odd = draw_world_cup(in, confed, key, rng);
  CHECK(odd.size() == 31);
  CHECK(std::set<uint32_t>(odd.begin(), odd.end()).size() == 31);
  return fails ? 1 : 0;
}
