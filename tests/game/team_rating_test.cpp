// Team rating: synthetic unit checks always; with PES_DATA, the 330 recorded team keys from game files only.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>

#include "competition/derby.h"
#include "pc/team_keys.h"
#include "team/rating.h"

#define ML_FLOOR 330  // pinned: ML squads reproduce all recorded keys (European-club ML, 2020-08-01)
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void unit() {
  using namespace pes::team;
  CHECK(position_code(0) == 0xc && position_code(11) == 1 && position_code(12) == 0 && position_code(-1) == 0);
  CHECK(team_rating(std::vector<uint8_t>{}) == 40);                       // all zero pads -> clamp up
  CHECK(team_rating(std::vector<uint8_t>(11, 99)) == 99);
  CHECK(team_rating(std::vector<uint8_t>(11, 98)) == 98);
  // sorted, only the top 11 count: 11 x 70 plus lower players
  std::vector<uint8_t> v(30, 50);
  for (int i = 0; i < 11; ++i) v[size_t(i) * 2] = 70;
  CHECK(team_rating(v) == 70);
  // fewer than 11 players: zeros fill the top 11 (5 x 88 = 440, /11 = 40)
  CHECK(team_rating(std::vector<uint8_t>(5, 88)) == 40);
  CHECK(team_rating(std::vector<uint8_t>(10, 99)) == 90);
  // player_rating on a tiny synthetic table: one position (code 0xc), one term of weight 100 on slot 1, no pairs mapped past it
  RatingTables t;
  t.pairs = {5, 1};
  t.positions.assign(13, 99); t.positions[0] = 0xc;
  t.slots.assign(23, 1); t.weights.assign(23 * 13, 0); t.weights[0] = 100;
  t.bonus_natural.assign(13, 0); t.bonus_natural[0] = 2;
  t.slots22.assign(22, 1); t.table.assign(100, 60);
  std::array<int32_t, kGetters> g{};
  g[5] = 75;  // slot 1 = 75 -> 75-25 = 50, weight 100 -> (5000+50)/100 = 50, +2 = 52
  CHECK(player_rating(g, t) == 52);
  g[0] = 12;  // code 0 -> not in the position list -> 0x46
  CHECK(player_rating(g, t) == 0x46);
  g[0] = 0; g[5] = 0;  // low ability -> v=1 -> (100+50)/100 = 1, +2 = 3 -> clamp 40
  CHECK(player_rating(g, t) == 40);
}

static void from_data(const char* data) {
  pes::vfs::Vfs vfs;
  vfs.mount_game(data);
  size_t over = 0;
  const auto keys = pes::platform::compute_team_keys(vfs, std::string(data) + "/../PES2021.exe", &over);
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/team_keys_2026-11-05.txt");
  CHECK(f.good());
  std::string tag, h, v;
  int ok = 0, total = 0;
  while (f >> tag) {
    if (tag != "KEY") { f.ignore(1 << 16, '\n'); continue; }
    f >> h >> v;
    const uint32_t id = pes::competition::team_id(uint32_t(std::stoul(h, nullptr, 16)));
    ++total;
    const auto it = keys.find(id);
    if (it != keys.end() && it->second == std::stoul(v)) ++ok;
    else std::printf("differs: team %u want %s got %d\n", id, v.c_str(), it == keys.end() ? -1 : int(it->second));
  }
  std::printf("teams with more than 40 rows: %zu\nteam ratings from data: %d of %d\n", over, ok, total);
  // The formula gives 330 of 330 on the recorded in-memory rosters (private probe, outside the repo). The captured
  // new-Master-League squads differ from PlayerAssignment.bin for 294 of 330 teams, so from files alone only 253 match.
  // Floor pins the file-roster result; do not raise it to 330 until the Master League squad build is ported.
  CHECK(total == 330 && ok >= 253);

  // Same recorded keys from the ML squad build (loans loaded, expired ones returned) for a European-club ML (2020-08-01).
  const auto mlkeys = pes::platform::compute_team_keys(vfs, std::string(data) + "/../PES2021.exe", nullptr, 20200801);
  std::ifstream f2(std::string(SOURCE_DIR) + "/tests/behaviour/competition/team_keys_2026-11-05.txt");
  int ml_ok = 0;
  while (f2 >> tag) {
    if (tag != "KEY") { f2.ignore(1 << 16, '\n'); continue; }
    f2 >> h >> v;
    const auto it = mlkeys.find(pes::competition::team_id(uint32_t(std::stoul(h, nullptr, 16))));
    if (it != mlkeys.end() && it->second == std::stoul(v)) ++ml_ok;
    else std::printf("ML differs: team %u want %s got %d\n", pes::competition::team_id(uint32_t(std::stoul(h, nullptr, 16))), v.c_str(), it == mlkeys.end() ? -1 : int(it->second));
  }
  std::printf("team ratings from ML squads: %d of %d\n", ml_ok, total);
  CHECK(ml_ok >= ML_FLOOR);
}

int main() {
  unit();
  if (const char* d = std::getenv("PES_DATA"); d && *d) from_data(d);
  else std::printf("PES_DATA unset: data check skipped\n");
  std::printf(fails ? "FAILED\n" : "team_rating ok\n");
  const char* d = std::getenv("PES_DATA");
  return fails ? 1 : (d && *d) ? 0 : 77;  // 77: the data check did not run (reported as skipped)
}
