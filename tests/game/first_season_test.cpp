// S1c E: a career's first January. The port's own new career (1 July 2020) is run and compared with the game's first-season captures (probes 33 and 39,
// March and May 2021).
//  * 12 December 2020: the Libertadores (regs 9 and 8) and AFC Champions League (reg 15) lists, as sets; reg 9 in the captures also holds the four play-off
//    winners. Argentina's league runs without a finished season before it, Brazil's and others have no matches yet: both take the entry-list rule.
//  * December 2020: the Club World Cup's clubs (no continental cup has been decided yet) and the winter tournament (reg 106).
//  * 1 January 2021: the calendar-year leagues and super cups, record for record (sides, rounds, dates and file order); the national cups are drawn, so
//    their clubs and dates.
//  * March to July 2021: the user club's friendly (reg 103).
//  * 1 January 2022: the leagues have a finished season, so the promotion between regs 29 and 163 takes place and the continental lists are full again.
// Needs PES_DATA and PES_PRIVATE; skips (77) without them.
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ml/continental_next.h"
#include "ml/date.h"
#include "ml/scene_automation.h"
#include "ml/season_run.h"
#include "pc/construct_world.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"
#include "vfs/vfs.h"

using namespace pes;
using namespace pes::ml;

namespace {
int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

std::set<uint32_t> ids(const std::vector<uint32_t>& handles) {
  std::set<uint32_t> s;
  for (uint32_t h : handles) s.insert(h >> 14);
  return s;
}
}  // namespace

int main() {
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !priv) { std::printf("PES_DATA or PES_PRIVATE missing: skipped\n"); return 77; }
  const std::string exe = std::string(data) + "/../PES2021.exe";
  vfs::Vfs files;
  files.mount_game(data);
  const MlTables t = platform::read_ml_tables(exe);
  const auto made = platform::construct_world(files, exe, 101, 0x049DA7B3u, World{}, {136021, 2, true});
  CHECK(made.ok());
  World w = made.world;
  CHECK(w.last_results && w.last_results->empty());
  competition::Xorshift128 rng;
  rng.s = made.rng.s;
  MlOptions unattended;
  unattended.scene_answer = first_answer();
  while (date_before(w.date, make_date(2020, 12, 12))) run_day(w, t, rng, nullptr, unattended);
  CHECK(!w.last_results->count(30));  // Argentina: running, never finished
  const LibertadoresNext lib = next_libertadores(w, t);
  const std::set<uint32_t> groups = ids(lib.groups), playoff = ids(lib.playoff), afc = ids(next_afc(w, t));
  CHECK(groups.size() == 28 && playoff.size() == 8 && afc.size() == 32);
  int compared = 0;
  for (const char* rel : {"/probe33/edit33.bin", "/probe39/edit39_1.bin"}) {
    std::ifstream in(std::string(priv) + rel, std::ios::binary);
    if (!in) { std::printf("%s missing: not compared\n", rel); continue; }
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), {});
    const World game = platform::load_ml_world(raw);
    CHECK(!game.last_results);  // a capture cannot tell
    std::set<uint32_t> winners;
    for (uint32_t id : ids(game.reg_teams.at(9))) if (!groups.count(id)) winners.insert(id);
    CHECK(game.reg_teams.at(9).size() == 32 && winners.size() == 4);
    CHECK(std::includes(playoff.begin(), playoff.end(), winners.begin(), winners.end()));
    CHECK(ids(game.reg_teams.at(8)) == playoff);
    CHECK(ids(game.reg_teams.at(15)) == afc);
    ++compared;
  }
  if (!compared) return 77;

  const auto run_to = [&](uint32_t date) { run_until(w, t, rng, date, unattended); };
  run_to(make_date(2021, 1, 1));
  if (std::ifstream in(std::string(priv) + "/probe33/edit33.bin", std::ios::binary); in) {
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), {});
    const World game = platform::load_ml_world(raw);
    using Row = std::array<uint32_t, 4>;  // round, home, away, date
    const auto rows = [](const World& x, int reg) {
      std::vector<Row> v;
      for (const Match& m : x.matches) if (m.reg == reg) v.push_back({uint32_t(m.round), m.home, m.away, m.date});
      return v;
    };
    const auto first = [](const World& x, int reg) { return std::find_if(x.matches.begin(), x.matches.end(), [&](const Match& m) { return m.reg == reg; })->record; };
    const std::vector<int> fixed{29, 166, 167, 67, 168, 169, 163, 97, 131, 52, 120, 162, 132, 165}, drawn{31, 54, 68, 126, 55, 127, 164};
    for (int reg : fixed) CHECK(!rows(game, reg).empty() && rows(w, reg) == rows(game, reg));
    for (int reg : drawn) {
      CHECK(ids(w.reg_teams.at(reg)) == ids(game.reg_teams.at(reg)));
      std::vector<std::pair<uint32_t, uint32_t>> a, b;
      for (const Row& r : rows(w, reg)) a.push_back({r[0], r[3]});
      for (const Row& r : rows(game, reg)) b.push_back({r[0], r[3]});
      std::sort(a.begin(), a.end());
      std::sort(b.begin(), b.end());
      CHECK(!b.empty() && a == b);
    }
    // December 2020: the Club World Cup without continental winners, and the winter tournament (drawn from its entry key) with the same dates.
    CHECK(w.reg_teams.at(1) == game.reg_teams.at(1) && rows(w, 1).size() == 4);
    std::vector<uint32_t> winter, winter_game;
    for (const Row& r : rows(w, 106)) winter.push_back(r[3]);
    for (const Row& r : rows(game, 106)) winter_game.push_back(r[3]);
    CHECK(winter.size() == 6 && winter == winter_game && ids(w.reg_teams.at(106)).size() == 4);
    // The file order (record numbers) of the leagues of both keys.
    for (const auto& group : {std::vector<int>{29, 166, 167, 67, 168, 169, 163, 31, 54, 68, 126}, std::vector<int>{52, 120, 162, 55, 127, 164, 97, 132, 165}})
      for (size_t i = 1; i < group.size(); ++i) CHECK(first(game, group[i - 1]) < first(game, group[i]) && first(w, group[i - 1]) < first(w, group[i]));
  }

  // The user club's yearly friendly (reg 103): filed on 6 March, played on 29 June, freed by the July build.
  const auto friendly = [&] { return std::count_if(w.matches.begin(), w.matches.end(), [](const Match& m) { return m.reg == 103; }); };
  CHECK(friendly() == 0);
  run_to(make_date(2021, 3, 7));
  if (std::ifstream in(std::string(priv) + "/probe33/edit33.bin", std::ios::binary); in) {
    const std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)), {});
    const World game = platform::load_ml_world(raw);
    const auto of = [](const World& x) { return *std::find_if(x.matches.begin(), x.matches.end(), [](const Match& m) { return m.reg == 103; }); };
    CHECK(friendly() == 1);
    if (friendly() == 1) {
      const Match a = of(w), b = of(game);
      CHECK(w.reg_teams.at(103).size() == 2 && (w.reg_teams.at(103)[1] >> 14) == 4971);
      CHECK(w.team_of(a.home)->user && game.team_of(b.home)->user && a.away == b.away && a.round == b.round && a.date == b.date && a.rules.leg == b.rules.leg);
      CHECK(a.date == make_date(2021, 6, 29));
    }
  }
  run_to(make_date(2021, 7, 2));
  CHECK(friendly() == 0);

  const std::set<uint32_t> top = ids(w.reg_teams.at(29));
  run_to(make_date(2022, 1, 1));
  CHECK(w.last_results->count(29) && w.last_results->count(51) && w.last_results->count(163));
  const std::set<uint32_t> next = ids(w.reg_teams.at(29));
  CHECK(next.size() == 20 && std::count_if(next.begin(), next.end(), [&](uint32_t c) { return !top.count(c); }) == 4);
  CHECK(w.reg_teams.at(9).size() == 28 && w.reg_teams.at(8).size() == 8 && w.reg_teams.at(15).size() == 32);

  // Every year again: the row of 6 March now holds the slots of both years. 45 of 45 captures between 7 March and 30 June 2022 hold the match.
  CHECK(friendly() == 0);
  run_to(make_date(2022, 3, 7));
  CHECK(friendly() == 1);
  for (const Match& m : w.matches) if (m.reg == 103) CHECK(m.date == make_date(2022, 6, 29) && w.team_of(m.home)->user);

  std::printf(fails ? "FAILED\n" : "first_season: %d captures equal\n", compared);
  return fails != 0;
}
