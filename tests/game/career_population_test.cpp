// Constructor stage K3: unit checks of ml::creation_population (the setup's player collection) on a small made-up world.
#include <cstdio>

#include "ml/career_population.h"
#include "ml/dev_pass.h"
#include "ml/start_type.h"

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
  CHECK(m[0].state == 0 && m[2].state == 1 && m[4].state == 1 && m[5].state == 10 && m[6].state == 2 && m[7].state == 3 && m[8].state == 2);
  CHECK(ml::special_club_states(0) == (std::array<int, 3>{4, 4, 10}) && ml::special_club_states(5) == (std::array<int, 3>{4, 10, 4}));
  // ml::user_region: the first league-period regulation (1, 6, 11, 49) listing the club; its region; the newface group via +0x76.
  {
    auto reg = [](int id, uint32_t period, uint32_t region, int parent, std::vector<uint32_t> teams) {
      ml::Regulation r;
      r.id = id; r.w308 = period << 23; r.w300 = region << 25; r.parent = parent; r.teams = std::move(teams);
      return r;
    };
    const std::vector<ml::Regulation> regs = {reg(2, 2, 1, -1, {7u << 14}),   // a cup (period 2) listing club 7: skipped
                                              reg(3, 11, 3, 9, {7u << 14}),   // split league, parent 9
                                              reg(4, 1, 5, -1, {7u << 14, 8u << 14}),
                                              reg(9, 12, 2, -1, {}),
                                              reg(10, 49, 6, -1, {11u << 14})};
    const auto a = ml::user_region(regs, 7);  // reg 3 (first in table order), region 3; group from parent 9 (region 2 -> group 2)
    CHECK(a.user_league == 3 && a.league_region == 3 && a.newface_region == 2);
    const auto b = ml::user_region(regs, 8);  // reg 4, region 5 -> group 1
    CHECK(b.user_league == 4 && b.league_region == 5 && b.newface_region == 1);
    const auto c = ml::user_region(regs, 11);  // period 49, region 6 -> group 4 -> list 0
    CHECK(c.user_league == 10 && c.league_region == 6 && c.newface_region == 0);
    const auto d = ml::user_region(regs, 99);  // in no league
    CHECK(d.user_league == -1 && d.league_region == 9 && d.newface_region == 0);
  }
  {  // ml::extra_team_list (0x1412659C0, branch 0x13): base-id dedupe while listing, keys 0x10/0x11 only without own fake slots, then the
     // variant ranking (the exe's pairs: variant 2 ranks 0, 3 ranks 1, 1 ranks 3) with ties dropping both
    const std::vector<std::pair<uint32_t, uint32_t>> rank = {{2, 0}, {3, 1}, {6, 2}, {1, 3}, {5, 4}, {4, 5}, {0, 6}};
    const uint32_t a = 100, a3 = 100 | 3u << 14, b1 = 200 | 1u << 14, b2 = 200 | 2u << 14, c = 300;
    std::map<int, std::vector<uint32_t>> keys = {{69, {a, c}}, {0, {a3, b1}}, {0x10, {b2, 400}}};
    // listing: a, c (key 69); a3 dropped (base 100 held), b1 (key 0); then the ranking: nothing else shares a base
    CHECK(ml::extra_team_list(keys, {69, 0}, 0x3FFFF, true, rank) == (std::vector<uint32_t>{a, c, b1}));
    // without own fake slots key 0x10 adds b2 (a different variant of base 200 is held: skipped) and 400
    CHECK(ml::extra_team_list(keys, {69, 0}, 0x3FFFF, false, rank) == (std::vector<uint32_t>{a, c, b1, 400}));
    // the ranking pass: two variants of one base listed under different bases? Not possible after the listing's base dedupe, so a list built
    // from one key with the same id twice keeps it (y == x is no rival) and a skipped id is not listed
    std::map<int, std::vector<uint32_t>> k2 = {{1, {c, c, a}}};
    CHECK(ml::extra_team_list(k2, {1}, a, true, rank) == (std::vector<uint32_t>{c}));
  }
  {  // ml::rebuild_user_squad: RebuildFromList's start-type step on four records (ids 1-4), user club 100 with file roster {1, 2}
    auto files = [] {
      std::vector<ml::PlayerFile> f(4);
      for (size_t i = 0; i < 4; ++i) f[i].id = uint32_t(i + 1);
      f[0].file_club = f[1].file_club = 100;
      f[2].state = f[3].state = 10;  // the region's special club
      return f;
    };
    auto ctl = files();
    std::map<uint32_t, std::vector<uint32_t>> r1 = {{100, {1, 2}}};
    CHECK(ml::rebuild_user_squad(ctl, r1, 100, false) == 2);
    CHECK(ctl[2].state == 2 && ctl[3].state == 2 && ctl[0].state == 0 && r1[100] == (std::vector<uint32_t>{1, 2}));
    auto ol = files();
    std::map<uint32_t, std::vector<uint32_t>> r2 = {{100, {1, 2}}};
    CHECK(ml::rebuild_user_squad(ol, r2, 100, true) == 2);
    CHECK(ol[0].state == 1 && ol[0].file_club == 0 && ol[1].state == 1 && ol[2].state == 0 && ol[2].file_club == 100 && ol[3].state == 0);
    CHECK(r2[100] == (std::vector<uint32_t>{3, 4}));  // record order
  }
  {  // ml::cap_state3_players (MLSetup_CapState3Players): 40 state-3 records stay; 42 records rated 10, 90, 50 and 39 x 60. The loop's
     // stale read value (10) lets every later entry swap in, so records 0 (10) and 1 (90) end past the 40th, not 0 and 2 as a true sort
     // would (hand trace of 0x14126B340's loop; spec_cap_state3.py checks the same rule against the emulated function).
    std::vector<ml::PlayerFile> f(42);
    for (size_t i = 0; i < f.size(); ++i) { f[i].state = 3; f[i].rating = 60; f[i].file_club = 7; }
    f[0].rating = 10; f[1].rating = 90; f[2].rating = 50;
    std::vector<ml::PlayerFile> f40(f.begin(), f.begin() + 40);
    CHECK(ml::cap_state3_players(f40) == 0);
    CHECK(ml::cap_state3_players(f) == 2);
    CHECK(f[0].state == 2 && f[1].state == 2 && f[0].file_club == 0 && f[1].file_club == 0 && f[2].state == 3);
    size_t n3 = 0;
    for (const auto& p : f) n3 += p.state == 3;
    CHECK(n3 == 40);
  }
  {  // ml::swap_user_division: user 1 in league 17 (division below: 18); lower clubs 2, 3, 4 with keys 3, 5, 5 (a tie for the top)
    const uint32_t u = 1u << 14, a = 2u << 14, b = 3u << 14, cc = 4u << 14;
    auto setup = [&](uint32_t w304, int below) {
      std::vector<ml::Regulation> regs(2);
      regs[0].id = 17; regs[0].w304 = w304; regs[0].below = below; regs[0].teams = {7u << 14, u};
      regs[1].id = 18; regs[1].teams = {a, b, cc};
      std::vector<ml::Team> teams(4);
      const uint32_t h[4] = {u, a, b, cc};
      for (size_t i = 0; i < 4; ++i) { teams[i].handle = h[i]; teams[i].kind = uint8_t(0x80 + i); }
      return std::make_pair(regs, teams);
    };
    auto key = [&](uint32_t t) -> uint8_t { return t == a ? 3 : 5; };
    {  // Original Lineup: the exchange sort keeps the first of the tied top (club 3); slots and kinds swap
      auto [regs, teams] = setup(0x40000000u, 18);
      const auto r = ml::swap_user_division(regs, teams, u, 17, true, key);
      CHECK(r.swapped == b && !r.unported);
      CHECK(regs[0].teams == (std::vector<uint32_t>{7u << 14, b}) && regs[1].teams == (std::vector<uint32_t>{a, u, cc}));
      CHECK(teams[0].kind == 0x82 && teams[2].kind == 0x80);
    }
    {  // no division below (+0x304 top bits not 0x40000000, or no +0x7E link): nothing moves
      auto [regs, teams] = setup(0x80000000u, 18);
      CHECK(ml::swap_user_division(regs, teams, u, 17, true, key).swapped == 0xFFFFFFFFu && regs[0].teams[1] == u);
      auto [r2, t2] = setup(0x40000000u, -1);
      CHECK(ml::swap_user_division(r2, t2, u, 17, true, key).swapped == 0xFFFFFFFFu && r2[0].teams[1] == u);
    }
    {  // Club Team Lineup: nothing moves; a special user kind takes a slot in the division below in both start types (branch A)
      auto [regs, teams] = setup(0x40000000u, 18);
      CHECK(ml::swap_user_division(regs, teams, u, 17, false, key).swapped == 0xFFFFFFFFu && regs[0].teams[1] == u);
      teams[0].kind = 0x49;
      const auto r = ml::swap_user_division(regs, teams, u, 17, false, key);
      CHECK(!r.unported && r.swapped != 0xFFFFFFFFu && r.swapped != u);
      CHECK(std::find(regs[1].teams.begin(), regs[1].teams.end(), u) != regs[1].teams.end());
    }
  }
  {  // the Original Lineup phase rules (ml/dev_pass.h)
    // candidates: the first strict maximum among the eligible; a later tie keeps the first; an ineligible higher value is skipped; 0 never
    CHECK(ml::first_strict_max({5, 9, 9, 3}, {true, true, true, true}) == 1);
    CHECK(ml::first_strict_max({5, 12, 9, 9}, {true, false, true, true}) == 2);
    CHECK(ml::first_strict_max({0, 0}, {true, true}) == -1 && ml::first_strict_max({7}, {false}) == -1);
    // the 0x16 pick: replay the draws on a copy of the generator; the bound stays n, a drawn young player costs a draw and is retried
    competition::Xorshift128 g;
    g.s = {0x071E6851u, 0x159A55E5u, 0x1F123BB5u, 0x05491333u};
    const std::vector<int> ages = {20, 21, 30, 19, 25};
    auto replay = [&](competition::Xorshift128 r, const std::vector<int>& a, int& draws) {
      draws = 0;
      for (size_t k = 0; k < a.size(); ++k) { ++draws; const uint32_t i = r.below(uint32_t(a.size())); if (a[i] > 0x15) return int(i); }
      return -1;
    };
    int draws = 0;
    auto r1 = g;
    const int want = replay(g, ages, draws);
    CHECK(ml::phase16_pick(ages, r1) == want && want >= 0 && (ages[size_t(want)] == 30 || ages[size_t(want)] == 25));
    auto r1b = g;
    for (int k = 0; k < draws; ++k) r1b.below(uint32_t(ages.size()));
    CHECK(r1.s == r1b.s);  // exactly the draws up to the hit
    // nobody older than 21: n draws, none picked
    const std::vector<int> young = {18, 19, 20, 21};
    auto r2 = g, r2b = g;
    CHECK(ml::phase16_pick(young, r2) == -1);
    for (int k = 0; k < 4; ++k) r2b.below(4);
    CHECK(r2.s == r2b.s);
    // several attempts: find a seed whose first draw hits a young player, so the pick needs more than one draw
    bool multi = false;
    for (uint32_t s0 = 1; s0 < 200 && !multi; ++s0) {
      competition::Xorshift128 h = g;
      h.s[0] = s0;
      int d = 0;
      const int k = replay(h, ages, d);
      if (d > 1 && k >= 0) { auto hh = h; multi = ml::phase16_pick(ages, hh) == k; }
    }
    CHECK(multi);
  }
  std::printf(fails ? "FAILED\n" : "career_population ok\n");
  return fails ? 1 : 0;
}
