// ml_squads: synthetic checks of the owner cap, club minimum, rating order, exclusions and expiry.
#include <cstdio>

#include "team/ml_squads.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

using namespace pes::team;

static MlInput base() {
  MlInput in;
  in.is_ml_team = [](uint32_t t) { return t < 100; };
  in.is_national = [](uint32_t t) { return t >= 50 && t < 60; };
  in.ml_date = 20200801;
  return in;
}
static bool has(const MlResult& r, uint32_t t, uint32_t p) {
  const auto it = r.rosters.find(t);
  if (it == r.rosters.end()) return false;
  for (uint32_t x : it->second) if (x == p) return true;
  return false;
}

static void fill(MlInput& in, uint32_t team, uint32_t first, uint32_t n) {
  for (uint32_t i = 0; i < n; ++i) in.rosters[team].push_back(first + i);
}

int main() {
  {  // owner cap: 38 + 4 loaned out = 42 > 40 cancels the 2 lowest-rated; tie keeps record order (10 before 12)
    MlInput in = base();
    fill(in, 1, 1000, 38);
    fill(in, 2, 2000, 20);
    for (uint32_t p : {10u, 11u, 12u, 13u}) in.rosters[2].push_back(p);
    in.players = {{10, 1, 20250630, 70}, {11, 1, 20250630, 80}, {12, 1, 20250630, 70}, {13, 1, 20250630, 60}};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded == (std::set<uint32_t>{11, 12}));
    CHECK(r.returned.empty() && has(r, 2, 10) && !has(r, 1, 10));
  }
  {  // club minimum: 12 on the roster, 3 loaned in -> 9 own < 11 cancels the 2 lowest-rated loaned-in players
    MlInput in = base();
    fill(in, 3, 3000, 9);
    for (uint32_t p : {30u, 31u, 32u}) in.rosters[3].push_back(p);
    fill(in, 4, 4000, 20);
    in.players = {{30, 4, 20200630, 75}, {31, 4, 20200630, 65}, {32, 4, 20200630, 70}};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded == (std::set<uint32_t>{30}));
    CHECK(r.returned == (std::set<uint32_t>{30}) && has(r, 4, 30) && !has(r, 3, 30) && has(r, 3, 31));
  }
  {  // exclusions: national-only, owner is the club, non-ML owner, no loan, non-ML club
    MlInput in = base();
    fill(in, 2, 2000, 20);
    fill(in, 3, 3000, 20);
    in.rosters[2].insert(in.rosters[2].end(), {21, 22, 23});
    in.rosters[1] = {};
    fill(in, 1, 1000, 20);
    in.rosters[55] = {20};
    in.rosters[3].push_back(24);
    in.rosters[150] = {25};
    in.players = {{20, 1, 0, 50}, {21, 2, 0, 50}, {22, 200, 0, 50}, {23, 0, 0, 50}, {24, 2, 0, 50}, {25, 1, 0, 50}};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded == (std::set<uint32_t>{24}));  // 20 national only, 21 at its owner, 22 owner not ML, 23 no owner, 25 club not ML
  }
  {  // expiry: loan_end < ml_date returns to owner, leaves the club roster, national kept
    MlInput in = base();
    fill(in, 2, 2000, 20);
    in.rosters[2].insert(in.rosters[2].end(), {40, 41});
    in.rosters[55] = {40};
    fill(in, 1, 1000, 20);
    in.players = {{40, 1, 20200731, 50}, {41, 1, 20200801, 50}};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded.size() == 2 && r.returned == (std::set<uint32_t>{40}));
    CHECK(!has(r, 2, 40) && has(r, 55, 40) && has(r, 1, 40) && r.rosters.at(1).back() == 40);
    CHECK(has(r, 2, 41) && !has(r, 1, 41));
  }
  std::printf(fails ? "FAILED\n" : "ml_squads ok\n");
  return fails ? 1 : 0;
}
