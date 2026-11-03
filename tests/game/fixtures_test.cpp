// league_round_table: structural properties of a round robin, for even and odd team counts and 1-3 legs.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <set>
#include "competition/fixtures.h"

using namespace pes::competition;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static void check(uint32_t n, uint32_t legs, bool first_home) {
  const auto t = league_round_table(n, legs, first_home);
  const uint32_t size = n + (n & 1), rounds = league_round_count(n, legs), per_leg = size - 1;
  CHECK(t.size() == legs && rounds == per_leg * legs);
  for (uint32_t leg = 0; leg < legs; ++leg) {
    const auto& m = t[leg];
    std::vector<std::set<uint32_t>> playing(rounds);  // teams playing in each round
    for (uint32_t i = 0; i < n; ++i) {
      CHECK(m[i][i].round == 55 && m[i][i].home == 2);
      for (uint32_t j = 0; j < n; ++j) {
        if (i == j) continue;
        const auto a = m[i][j], b = m[j][i];
        CHECK(a.round == b.round && a.home + b.home == 1);           // mirrored, one side at home
        CHECK(a.round >= per_leg * leg && a.round < per_leg * (leg + 1));  // inside this leg's rounds
        if (i < j) { CHECK(playing[a.round].insert(i).second && playing[a.round].insert(j).second); }  // once per round
        if (leg > 0) { CHECK(t[leg - 1][i][j].home + a.home == 1); }  // home and away swap between legs
      }
      if (n & 1) { CHECK(m[i][n].round == 55 && m[i][n].home == 2); }  // the dummy column stays empty (bye)
    }
    for (uint32_t r = per_leg * leg; r < per_leg * (leg + 1); ++r) {
      CHECK(playing[r].size() == ((n & 1) ? n - 1 : n));  // everyone plays, except one bye when odd
    }
  }
}

// Replay: the game's table for regulation 17 (20 teams, 2 legs, flag 0) at RoundTable's return, cell by cell.
static void replay(const char* path) {
  const auto t = league_round_table(20, 2, false);
  std::ifstream f(path);
  int cells = 0;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("RTR ", 0) != 0) continue;
    std::istringstream in(l.substr(4));
    unsigned leg = 0, row = 0; char colon = 0;
    in >> leg >> row >> colon;
    for (unsigned j = 0; j < 20; ++j) {
      unsigned r = 0, h = 0; char comma = 0;
      in >> r >> comma >> h;
      CHECK(leg < 2 && row < 20 && t[leg][row][j].round == r && t[leg][row][j].home == h);
      ++cells;
    }
  }
  CHECK(cells == 800);
  std::printf("replay: %d cells\n", cells);
}

int main(int argc, char** argv) {
  if (argc > 1) replay(argv[1]);
  for (uint32_t n : {2u, 4u, 6u, 18u, 20u, 3u, 5u, 9u})
    for (uint32_t legs : {1u, 2u, 3u}) { check(n, legs, false); check(n, legs, true); }
  // Home balance for an even league: over two legs every team has n-1 home matches.
  const auto t = league_round_table(20, 2, false);
  for (uint32_t i = 0; i < 20; ++i) {
    int home = 0;
    for (const auto& m : t) for (uint32_t j = 0; j < 20; ++j) if (j != i) home += m[i][j].home == 1;
    CHECK(home == 19);
  }
  CHECK(league_round_table(1, 2, false).empty() && league_round_count(1, 2) == 0);
  std::printf(fails ? "%d failure(s)\n" : "all passed\n", fails);
  return fails != 0;
}
