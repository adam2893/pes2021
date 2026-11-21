// K5a: unit checks of ml::build_venue_table on made-up rows: stadiums out of id order, an availability set that drops one, and a
// weight table longer than the 500 entries the loader keeps.
#include <cstdio>

#include "ml/venue_table.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  std::vector<uint8_t> st(3 * 0x188, 0);
  const uint16_t ids[3] = {40, 7, 19};  // a mod's rows need not be in id order
  for (size_t i = 0; i < 3; ++i) { st[i * 0x188 + 4] = uint8_t(ids[i]); st[i * 0x188 + 5] = uint8_t(ids[i] >> 8); }
  std::vector<uint8_t> w(502 * 8, 0);
  for (size_t i = 0; i < 502; ++i) {
    w[i * 8] = uint8_t(i);  w[i * 8 + 1] = uint8_t(i >> 8);
    w[i * 8 + 4] = 15;
    w[i * 8 + 5] = 0xA5;  // weight 0x25: bit 7 is not part of it
  }
  auto t = ml::build_venue_table(st, w);
  CHECK((t.stadiums == std::vector<uint16_t>{7, 19, 40}));
  CHECK(t.pairs.size() == 500);
  CHECK(t.pairs[499].stadium == 499 && t.pairs[0].kind == 15 && t.pairs[0].weight == 0x25);
  t = ml::build_venue_table(st, w, std::set<uint16_t>{40, 7});
  CHECK((t.stadiums == std::vector<uint16_t>{7, 40}));
  t = ml::build_venue_table({}, {});
  CHECK(t.stadiums.empty() && t.pairs.empty());
  std::printf(fails ? "FAILED\n" : "venue_table_unit ok\n");
  return fails ? 1 : 0;
}
