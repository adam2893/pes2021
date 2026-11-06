// CPU match outcome and score: replays probe 32 (292 matches) from the logged states, ratings and k; with PES_DATA
// also compares the logged in-season ratings with the team ratings computed from the game files.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "competition/derby.h"
#include "competition/match_sim.h"
#include "pc/team_keys.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
using namespace pes::competition;

struct Row { std::array<uint32_t, 4> s; uint32_t home, away; int rh, ra; std::string k; int gh, ga; };

static std::vector<Row> load() {
  std::ifstream f(std::string(SOURCE_DIR) + "/tests/behaviour/competition/matchsim_run32_2026-11-06.txt");
  CHECK(f.good());
  std::vector<Row> v;
  std::string line;
  while (std::getline(f, line)) {
    std::istringstream is(line);
    std::string tag, h;
    if (!(is >> tag) || tag != "MATCH") continue;
    Row r;
    for (auto& w : r.s) { is >> h; w = uint32_t(std::stoul(h, nullptr, 16)); }
    is >> h; r.home = uint32_t(std::stoul(h, nullptr, 16));
    is >> h; r.away = uint32_t(std::stoul(h, nullptr, 16));
    is >> r.rh >> r.ra >> r.k >> r.gh >> r.ga;
    v.push_back(r);
  }
  return v;
}

static void unit() {
  CHECK(formation_goal_bonus({0, 1, 1, 2, 2, 4, 4, 6, 6, 9, 9}) == 0);  // two code-1 slots, four mids
  CHECK(formation_goal_bonus({0, 1, 2, 2, 3, 4, 9, 9, 10, 11, 12}) == 3);  // one code 1 (1), one mid (+1), five forwards (+1)
  CHECK(formation_goal_bonus({0, 2, 2, 3, 3, 9, 9, 10, 10, 11, 12}) == 4);  // no code 1, no mids, six forwards
}

int main() {
  unit();
  const auto rows = load();
  int ok = 0;
  for (const auto& r : rows) {
    Xorshift128 rng;
    rng.s = r.s;
    const auto o = draw_outcome(uint8_t(r.rh), uint8_t(r.ra), rng);
    const int k = r.k == "-" ? 0 : std::stoi(r.k);
    const bool draw_seen = r.k == "-";
    const auto g = draw_score(o, uint8_t(r.rh), uint8_t(r.ra), k, rng);
    ok += (o == kDraw) == draw_seen && g.first == r.gh && g.second == r.ga;
  }
  std::printf("matches %zu, outcome and score exact %d\n", rows.size(), ok);
  CHECK(rows.size() == 292 && ok == 292);
  if (const char* d = std::getenv("PES_DATA"); d && *d) {
    pes::vfs::Vfs vfs;
    vfs.mount_game(d);
    const auto keys = pes::platform::compute_team_keys(vfs, std::string(d) + "/../PES2021.exe", nullptr, 20200801);
    std::map<uint32_t, int> logged;
    for (const auto& r : rows) { logged[team_id(r.home)] = r.rh; logged[team_id(r.away)] = r.ra; }
    int same = 0;
    for (const auto& [t, v] : logged) {
      const auto it = keys.find(t);
      same += it != keys.end() && it->second == v;
    }
    // Informational: the logged ratings are mid-season (squads and players may have changed since ML start).
    std::printf("logged in-season ratings equal to the ML-start ratings from files: %d of %zu teams\n", same, logged.size());
  }
  std::printf(fails ? "FAILED\n" : "match_sim ok\n");
  return fails ? 1 : 0;
}
