// The order of an eleven on the pages around a match: two elevens as the original listed them, and for any positions every man once, by position.
#include <algorithm>
#include <cstdio>
#include <random>

#include "menu/lineup_order.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  using namespace pes::menu;
  CHECK((match_menu_order({0, 1, 1, 3, 2, 5, 5, 7, 6, 8, 12}) == Eleven{0, 2, 1, 4, 3, 5, 6, 8, 7, 9, 10}));   // the lab's Dijon
  CHECK((match_menu_order({0, 1, 1, 1, 3, 2, 4, 4, 10, 9, 12}) == Eleven{0, 2, 3, 1, 5, 4, 7, 6, 9, 8, 10}));  // and Belenenses
  std::mt19937 random(1);
  for (int round = 0; round < 20000; ++round) {
    std::array<int, 11> positions;
    for (int& p : positions) p = int(random() % (round % 2 ? 13 : 3));
    for (const bool menu : {true, false}) {
      const Eleven e = menu ? match_menu_order(positions) : ratings_order(positions);
      CHECK(std::is_sorted(e.begin(), e.end(), [&](size_t a, size_t b) { return menu ? positions[a] < positions[b] : std::pair(positions[a], a) < std::pair(positions[b], b); }));
      Eleven men = e;
      std::sort(men.begin(), men.end());
      for (size_t i = 0; i < men.size(); ++i) CHECK(men[i] == i);
    }
  }
  std::printf("the order of an eleven: %d failures\n", fails);
  return fails != 0;
}
