// S1E-8: the popularity awards against captures on both sides of the days that give them: from the World of the first capture the day's awards, then
// the popularity of every player against the second capture. The award tables of the competitions, which a capture does not hold, are the port's own
// season_awards on the same matches (compared with the game's in awards_probe77_test). Then what follows from it: the fans of the user's club, counted
// from the port's popularity on the squad of the second capture, against the number the game stored there, and the income figure
// of the new season, which the game computes from the fans.
// Skips (77) without PES_DATA / PES_PRIVATE.
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

#include "capture_awards.h"
#include "ml/awards.h"
#include "ml/finance.h"
#include "ml/ml_day.h"
#include "ml/popularity_awards.h"
#include "ml/regulation_queries.h"
#include "pc/editdata.h"
#include "pc/exe_tables.h"

namespace {
using pes::ml::World;

std::vector<uint8_t> slurp(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  return {std::istreambuf_iterator<char>(f), {}};
}

// older: tables that depend on what their players were on the day of the final, which has changed since (a year older, developed): the table is made with
// the players and squads of a capture of that time.
struct Older { int reg; const char* players; };
struct Case { const char *before, *after, *what; std::vector<Older> older = {}; };
const Case kCases[] = {
    {"probe42/edit42_7.bin", "probe42/edit42_8.bin", "30 June 2021"},
    {"probe47/edit47_11.bin", "probe47/edit47_12.bin", "30 June 2022"},
    {"probe75/edit75_3.bin", "probe75/edit75_4.bin", "30 June 2022, another career"},
    {"probe114/out/edit114_20230630.bin", "probe114/out/edit114_20230701.bin", "30 June 2023",
     {{1, "probe51/edit51_1.bin"}, {35, "probe50/edit50_7.bin"}}},  // Club World Cup of December 2022, World Cup of summer 2022
    {"probe51/edit51_2.bin", "probe51/edit51_3.bin", "1 January 2023"},
    {"probe43/edit43_26.bin", "probe43/edit43_27.bin", "27 August 2021"},
    {"probe50/edit50_7.bin", "probe50/edit50_8.bin", "27 August 2022"},
    {"probe45/edit45_19.bin", "probe45/edit45_20.bin", "29 December 2021"},
    {"probe114/out/edit114_20231229.bin", "probe114/out/edit114_20231230.bin", "29 December 2023"},
    {"probe43/edit43_37.bin", "probe43/edit43_38.bin", "21 September 2021, call-up day"},
};
}  // namespace

int main(int argc, char**) {
  const bool verbose = argc > 1;
  const char *data = std::getenv("PES_DATA"), *priv = std::getenv("PES_PRIVATE");
  if (!data || !*data || !priv || !*priv) { std::printf("PES_DATA or PES_PRIVATE not set: skipped\n"); return 77; }
  const auto t = pes::platform::read_ml_tables(std::string(data) + "/../PES2021.exe");
  int bad = 0, moved = 0, seasons = 0;
  for (const Case& c : kCases) {
    const auto a = slurp(std::string(priv) + "/" + c.before), b = slurp(std::string(priv) + "/" + c.after);
    if (a.empty() || b.empty()) { std::printf("FAIL: %s or %s missing\n", c.before, c.after); return 1; }
    World w = pes::platform::load_ml_world(a);
    const World before = w, game = pes::platform::load_ml_world(b);
    pes::test::make_awards(w, t.competitions, w.date);
    for (const Older& o : c.older) {
      World then = w;
      const World people = pes::platform::load_ml_world(slurp(std::string(priv) + "/" + o.players));
      then.players = people.players;
      then.dev = people.dev;
      then.teams = people.teams;  // the national squads change on every call-up day
      w.awards.at(o.reg) = pes::ml::season_awards(then, t.competitions, o.reg);
    }
    w.players_of_year = game.players_of_year;  // one of them is chosen on the day that gives him the award
    pes::ml::popularity_awards_day(w, t.competitions);
    int changed = 0, wrong = 0, replaced = 0;
    std::map<int, int> off;
    for (size_t i = 0; i < w.players.size() && i < game.players.size(); ++i) {
      const auto &pb = before.players[i], &pg = game.players[i];
      // The season switch has already put a youth (state 2) into a retired player's record.
      if (pg.age < pb.age || ((pg.w13c & 15) == 2 && (pb.w13c & 15) != 2)) { ++replaced; continue; }
      changed += pg.f13c != pb.f13c;
      if (w.players[i].f13c == pg.f13c) continue;
      ++wrong;
      ++off[int(pg.f13c) - int(w.players[i].f13c)];
      if (verbose && wrong <= 40) std::printf("  player %zu team %#x: before %u game %u port %u\n", i, w.players[i].team0, pb.f13c, pg.f13c, w.players[i].f13c);
    }
    std::printf("%-32s %5d players changed in the game, %d differ in the port (%d records given to youths)\n", c.what, changed, wrong, replaced);
    if (verbose) for (const auto& [d, n] : off) std::printf("    off by %d: %d\n", d, n);
    bad += wrong != 0 || changed == 0;
    const auto fans = [&](const World& popularity) {
      World g = game;
      for (size_t i = 0; i < g.players.size() && i < popularity.players.size(); ++i) g.players[i].f13c = popularity.players[i].f13c;
      pes::ml::recount_fans(g);
      return g.finance.fans;
    };
    if (game.finance.loaded && game.user_team()) {
      // Two captures were taken before the game counted again at the end of the step: they still hold the number without the day's awards.
      const uint32_t port = fans(w), old = fans(before);
      const bool counted = game.finance.fans == port;
      std::printf("    fans: game %u, port %u, without the day's awards %u%s\n", game.finance.fans, port, old, counted ? "" : " (not yet counted again)");
      bad += !counted && game.finance.fans != old;
      moved += counted && port != old;
      if (replaced > 0) {  // past the season switch: the season's income figure, varied by one of 21 draws, stands for these fans and not for the old
        const auto drawn = [&](uint32_t f) {
          int d = 0;
          while (d < 21 && pes::ml::season_vary(pes::ml::season_b(f, game.finance.rank_pos), d) != game.finance.season_b) ++d;
          return d < 21;
        };
        std::printf("    season's income figure %d: from the port's fans %s, without the awards %s\n", game.finance.season_b, drawn(port) ? "yes" : "NO", drawn(old) ? "yes" : "no");
        bad += !drawn(port) || drawn(old);
        ++seasons;
      }
    }
  }
  std::printf("%d days on which the awards move the fans and the game's number agrees\n", moved);
  return bad != 0 || moved < 4 || seasons != 2;
}
