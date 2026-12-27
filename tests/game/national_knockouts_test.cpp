// The knockout rounds of the national teams' tournaments against the captures that hold them: the European championship (probe 42, 11 July 2021) and
// the World Cup (probe 47, 10 July 2022). From the groups' results alone: the entrants in bracket order, then the filed matches (record, round,
// date, sides, tie rules). The other two tournaments: src/tools/oracle/spec_national_knockouts.py.
// Needs PES_DATA (exe next to the data dir) and PES_PRIVATE; skips otherwise.
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ml/national_knockouts.h"
#include "ml/season_build.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

using namespace pes::ml;
static int fails = 0;
#define CHECK(c, ...) do { if (!(c)) { std::printf("FAIL %s:%d %s ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); ++fails; } } while (0)

int main() {
  const char* data = std::getenv("PES_DATA");
  const char* priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE unset: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  struct Case { const char* file; int groups, knockout; size_t matches; };
  for (const Case& c : {Case{"/probe42/edit42_18.bin", 41, 42, 15}, Case{"/probe47/edit47_21.bin", 34, 35, 16}}) {
    std::ifstream f(std::string(priv) + c.file, std::ios::binary);
    if (!f.good()) { std::printf("%s missing: skipped\n", c.file); return 77; }
    const World game = pes::platform::load_ml_world({std::istreambuf_iterator<char>(f), {}});
    World w = game;
    std::erase_if(w.matches, [&](const Match& m) { return m.reg == c.knockout; });
    for (auto& day : w.day_matches)
      std::erase_if(day, [&](int r) { return std::none_of(w.matches.begin(), w.matches.end(), [&](const Match& m) { return int(m.record) == r; }); });
    w.reg_teams.erase(c.knockout);

    const auto entrants = national_knockout_entrants(w, c.groups);
    CHECK(entrants == game.reg_teams.at(c.knockout), "%s", c.file);
    if (entrants.empty()) continue;
    pes::competition::Xorshift128 rng;
    refile_regulation(w, t.competitions, c.knockout, entrants, rng, false, nullptr, w.year);
    std::vector<Match> a, b;
    for (const Match& m : game.matches) if (m.reg == c.knockout) a.push_back(m);
    for (const Match& m : w.matches) if (m.reg == c.knockout) b.push_back(m);
    CHECK(a.size() == c.matches && b.size() == a.size(), "%zu %zu", a.size(), b.size());
    for (size_t i = 0; i < a.size() && i < b.size(); ++i) {
      const auto &x = a[i], &y = b[i];
      CHECK(x.record == y.record && x.round == y.round && x.date == y.date && x.home == y.home && x.away == y.away, "%s match %zu", c.file, i);
      CHECK(x.rules.leg == y.rules.leg && x.rules.penalties == y.rules.penalties && x.rules.extra_time == y.rules.extra_time, "%s rules %zu", c.file, i);
    }
    // The rows of the year's 365 days, in order (the loader's row 365 lies past the game's table).
    for (size_t d = 0; d < 365; ++d) CHECK(w.day_matches[d] == game.day_matches[d], "%s day row %zu", c.file, d);
  }
  CHECK(national_knockout_entrants(World{}, 41).empty(), "no groups");
  std::printf(fails ? "FAILED\n" : "national_knockouts ok\n");
  return fails != 0;
}
