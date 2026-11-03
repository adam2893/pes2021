// league_round_table: structural properties of a round robin, for even and odd team counts and 1-3 legs.
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <set>
#include <cstdlib>
#include "competition/fixtures.h"
#include "pe_read.h"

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

// Replay of tests/behaviour/competition/fixtures_2026-11-03.txt: every league's table at RoundTable's return,
// cell by cell (shape and flag from its RTE line); with PES_DATA also the big-league calendars (case 5 ids).
struct Shape { uint32_t legs = 0, teams = 0; bool flag = false; };
static std::map<unsigned, Shape> shapes;
static void replay(const char* path) {
  std::ifstream f(path);
  int cells = 0;
  std::map<unsigned, RoundTable> tables;
  for (std::string l; std::getline(f, l);) {
    if (l.rfind("RTE ", 0) == 0) {
      unsigned n, id, fl, legs, size, odd;
      if (std::sscanf(l.c_str(), "RTE n=%u id=%u flag=%u legs=%u size=%u odd=%u", &n, &id, &fl, &legs, &size, &odd) == 6)
        shapes[id] = {legs, size - odd, fl != 0};
      continue;
    }
    if (l.rfind("RTR ", 0) != 0) continue;
    std::istringstream in(l.substr(4));
    unsigned id = 0, leg = 0, row = 0; char colon = 0;
    in >> id >> leg >> row >> colon;
    CHECK(shapes.count(id) == 1);
    auto& t = tables[id];
    if (t.empty()) t = league_round_table(shapes[id].teams, shapes[id].legs, shapes[id].flag);
    for (unsigned j = 0;; ++j) {
      unsigned r = 0, h = 0; char comma = 0;
      if (!(in >> r >> comma >> h)) break;
      CHECK(leg < t.size() && row < t[leg].size() && j < t[leg][row].size() && t[leg][row][j].round == r && t[leg][row][j].home == h);
      ++cells;
    }
  }
  CHECK(shapes.size() == 20 && cells == 12416);
  std::printf("replay: %zu leagues, %d cells\n", shapes.size(), cells);
}

static void calendar_unit() {
  std::vector<RoundDate> base;
  for (int r = 0; r < 6; ++r) base.push_back({100 + r, r, 2});
  const int32_t d14[] = {1, 3}, d16[] = {4}, d18[] = {5};
  auto c = big_league_calendar(base, 14, d14, d16, d18);
  CHECK(c.size() == 4 && c[0].day == 100 && c[1].day == 102 && c[2].day == 104 && c[3].day == 105);
  CHECK(c[0].round == 0 && c[1].round == 1 && c[2].round == 2 && c[3].round == 3);
  CHECK(big_league_calendar(base, 16, d14, d16, d18).size() == 5);
  CHECK(big_league_calendar(base, 18, d14, d16, d18).back().day == 104);
  CHECK(big_league_calendar(base, 19, d14, d16, d18).size() == 6);
}

// The game's own tables (pinned exe, FINDINGS 2026-11-03 fixture dates): 38-entry base and the three drop lists.
static void calendar_exe(const char* data, const char* capture) {
  const std::string exe = std::string(data) + "/../PES2021.exe";
  const std::string b = pe_read(exe, 0x14298ed80, 38 * 12), l14 = pe_read(exe, 0x14298ef78, 48),
                    l16 = pe_read(exe, 0x14298ef58, 32), l18 = pe_read(exe, 0x14298ef48, 16);
  CHECK(b.size() == 38 * 12 && l14.size() == 48 && l16.size() == 32 && l18.size() == 16);
  if (fails) return;
  std::vector<RoundDate> base;
  for (int i = 0; i < 38; ++i) base.push_back({int32_t(pe_u32(b, i * 12)), int32_t(pe_u32(b, i * 12 + 4)), int32_t(pe_u32(b, i * 12 + 8))});
  auto list = [](const std::string& s) { std::vector<int32_t> v; for (size_t i = 0; i < s.size(); i += 4) v.push_back(int32_t(pe_u32(s, i))); return v; };
  const auto d14 = list(l14), d16 = list(l16), d18 = list(l18);
  CHECK(base.front().day == 233 && base.back().day == 142);  // season from 21 Aug to 22 May (day of year)
  for (int i = 0; i < 38; ++i) CHECK(base[i].round == i && base[i].flags == 2);
  CHECK(big_league_calendar(base, 20, d14, d16, d18).size() == 38);
  CHECK(big_league_calendar(base, 18, d14, d16, d18).size() == 34);
  CHECK(big_league_calendar(base, 16, d14, d16, d18).size() == 30);
  CHECK(big_league_calendar(base, 14, d14, d16, d18).size() == 26);
  // A double round robin of n teams needs 2(n-1) rounds: the calendar sizes match 20, 18, 16, 14 teams exactly.
  for (uint32_t n : {20u, 18u, 16u, 14u}) CHECK(big_league_calendar(base, n, d14, d16, d18).size() == league_round_count(n, 2));
  // Game's date lists for the case-5 ids (FootballLife: 17-22, 50, 99, 116, 118), teams from the RTE shapes.
  std::ifstream f(capture);
  int lists = 0;
  for (std::string l; std::getline(f, l);) {
    unsigned id = 0, n = 0;
    if (std::sscanf(l.c_str(), "DT id=%u n=%u:", &id, &n) != 2) continue;
    if (!((id >= 17 && id <= 22) || id == 50 || id == 99 || id == 116 || id == 118) || !shapes.count(id)) continue;
    const auto want = big_league_calendar(base, shapes[id].teams, d14, d16, d18);
    std::istringstream in(l.substr(l.find(':') + 1));
    size_t k = 0;
    for (int d, r, fl;; ++k) {
      char c1, c2;
      if (!(in >> d >> c1 >> r >> c2 >> fl)) break;
      CHECK(k < want.size() && want[k].day == d && want[k].round == r && want[k].flags == fl);
    }
    CHECK(k == n && n == want.size());
    ++lists;
  }
  CHECK(lists == 9);
  std::printf("calendar: %d big-league date lists replayed\n", lists);
}

int main(int argc, char** argv) {
  calendar_unit();
  if (argc > 1) replay(argv[1]);
  if (const char* d = std::getenv("PES_DATA"); d && *d && argc > 1) calendar_exe(d, argv[1]);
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
