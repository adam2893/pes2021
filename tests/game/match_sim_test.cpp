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

static void unit_ties() {
  TieRules single{2, true, true, false, 0, 0};
  CHECK(!result_allowed({1, 1}, single) && result_allowed({2, 1}, single));
  CHECK(result_allowed({1, 1}, TieRules{2, false, false, false, 0, 0}));  // no ET, no penalties: a draw stands
  CHECK(result_allowed({0, 0}, TieRules{}));                              // league
  TieRules second{1, true, true, true, 2, 1};  // this home side won the first leg 2-1 (away from home)
  CHECK(result_allowed({0, 0}, second));    // aggregate 2-1
  CHECK(!result_allowed({0, 1}, TieRules{1, true, true, false, 1, 0}));  // 1-1 on aggregate, no away goals
  CHECK(result_allowed({1, 2}, TieRules{1, true, true, true, 1, 0}));    // 2-2, away goals 1 v 2: decided
  // Penalties: Below(1) is always 0, so the home side wins; 4..7 v one less.
  Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  MatchGoals g;
  CHECK(penalties(g, rng) == kHomeWin && g.pen_home >= 4 && g.pen_home <= 7 && g.pen_away == g.pen_home - 1);
  // Extra time without penalties never ends level.
  for (int i = 0; i < 50; ++i) { MatchGoals e; CHECK(extra_time(e, TieRules{2, true, false}, rng) != kDraw); }
  // 0x144ADC450: leg 1 with et_away_goals, a level extra time with goals goes to the away side; 0-0 or the flag clear does not
  const TieRules et1{1, true, false};
  int level_goals = 0, level_nil = 0;
  for (int i = 0; i < 400; ++i) {
    Xorshift128 c = rng;  // the two Below(3) draws extra_time will make
    const int a = int(c.below(3)), b = int(c.below(3));
    if (a != b) { rng = c; continue; }
    Xorshift128 c2 = rng;
    MatchGoals e, f;
    const MatchOutcome o = extra_time(e, et1, rng, true), plain = extra_time(f, et1, c2);
    CHECK(plain == kHomeWin && f.et_home == b + 1);  // without the flag: home + 1
    if (b != 0) { ++level_goals; CHECK(o == kAwayWin && e.et_home == b && e.et_away == b); }
    else { ++level_nil; CHECK(o == kHomeWin && e.et_home == 1); }
  }
  CHECK(level_goals > 0 && level_nil > 0);
}

static void unit() {
  unit_ties();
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
