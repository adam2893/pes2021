// Which strips stand ready for a match: four pairs as the original showed them (lab, FINDINGS 2027-01-02), and the file's rows.
#include <cstdio>

#include "menu/strips.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)

int main() {
  using namespace pes::menu;
  using Pair = std::array<size_t, 2>;
  const auto plain = [](uint8_t order, Strip::Rgb c) { return Strip{order, 0, c, c}; };
  const std::vector<Strip> albania{plain(0, {0xC5, 0x20, 0x2B}), plain(1, {0xD7, 0xD7, 0xD7})}, andorra{plain(0, {0xD7, 0x3B, 0x3B}), plain(1, {0x28, 0x39, 0x8B})},
      belgium{plain(0, {0x93, 0x2F, 0x3A}), {1, 10, {0xF7, 0xC5, 0x33}, {0xF7, 0xC5, 0x33}}};
  CHECK((strips_apart(albania, andorra, false) == Pair{1, 0}));
  CHECK((strips_apart(albania, belgium, false) == Pair{1, 0}));
  CHECK((strips_apart(andorra, belgium, false) == Pair{1, 1}));
  CHECK((strips_apart(albania, albania, true) == Pair{0, 1}));
  const std::vector<Strip> one{plain(0, {1, 2, 3})};
  CHECK((strips_apart(one, one, true) == Pair{0, 0}));

  std::vector<uint8_t> file(85, 0xFF);
  const uint8_t row[] = {7, 0, 0, 0, 3, 1, 4, 1, 2, 3, 4, 5, 6, 0x10, 0, 9, 9, 9, 9, 9, 9, 0, 2, 7, 8, 9, 10, 11, 12};
  std::copy(std::begin(row), std::end(row), file.begin());
  const auto teams = team_strips(file);
  CHECK(teams.size() == 1 && teams.at(7).size() == 2);
  CHECK(teams.at(7)[0].order == 0 && teams.at(7)[0].pattern == 2 && (teams.at(7)[0].second == Strip::Rgb{10, 11, 12}) && teams.at(7)[1].order == 1);
  std::printf("strips: %d failures\n", fails);
  return fails != 0;
}
