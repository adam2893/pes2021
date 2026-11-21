// Constructor stage K3: unit checks of ml::creation_population (the setup's player collection) on a small made-up world.
#include <cstdio>

#include "ml/career_population.h"

using namespace pes;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

int main() {
  ml::PopulationInput in;
  // players 1-9 plus a variant of 2 (bit 18 set) with the same nationality and a variant of 3 with another
  in.players = {1, 2, 3, 4, 5, 6, 7, 8, 9, 2 | 0x40000u, 3 | 0x40000u, 10, 11, 12};
  for (uint32_t id : in.players) in.nationality[id] = 7;
  in.nationality[3 | 0x40000u] = 8;
  in.rosters = {{100, {1, 2}}, {200, {2 | 0x40000u, 3 | 0x40000u, 4}}, {300, {5}}, {400, {6}}, {500, {13}}};
  in.teams = {{100, 0, {1, 2, 99}}, {200, 1, {2 | 0x40000u, 3 | 0x40000u, 4}}};  // 99 has no record
  in.extra_teams = {300};
  in.special_clubs = {400, 0, 0};
  in.special_state = ml::special_club_states(1);
  in.newface = {std::vector<uint32_t>{7}, {8}, {}, {}};
  in.newface_region = 1;
  in.excluded = {10};
  const auto m = ml::creation_population(in);
  std::vector<uint32_t> ids;
  for (const auto& x : m) ids.push_back(x.id);
  // club 1, 2; nation: variant of 2 skipped, variant of 3 kept (other nationality), 4; extra 5; special 6; newfaces 7, 8; free 3, 9, 11, 12
  const std::vector<uint32_t> want = {1, 2, 3 | 0x40000u, 4, 5, 6, 7, 8, 3, 9, 11, 12};
  CHECK(ids == want);
  CHECK(m[0].state == 0 && m[2].state == 1 && m[4].state == 1 && m[5].state == 2 && m[6].state == 2 && m[7].state == 3 && m[8].state == 2);
  CHECK(ml::special_club_states(0) == (std::array<int, 3>{4, 4, 2}) && ml::special_club_states(5) == (std::array<int, 3>{4, 2, 4}));
  std::printf(fails ? "FAILED\n" : "career_population ok\n");
  return fails ? 1 : 0;
}
