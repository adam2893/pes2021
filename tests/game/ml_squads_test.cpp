// ml_squads: synthetic checks of the loan cap, value order, exclusions and expiry.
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

int main() {
  {  // cap: owner 1 has 38 file players, room for 2 loans; value order, tie by id
    MlInput in = base();
    for (uint32_t i = 0; i < 38; ++i) in.rosters[1].push_back(1000 + i);
    in.rosters[2] = {10, 11, 12, 13};
    in.players = {{10, 1, 20250630, 70}, {11, 1, 20250630, 80}, {12, 1, 20250630, 70}, {13, 1, 20250630, 60}};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded == (std::set<uint32_t>{10, 11}));  // 80 first, then tie 70: id 10 before 12
    CHECK(r.returned.empty() && has(r, 2, 10) && !has(r, 1, 10));
  }
  {  // exclusions: national-only, owner already rostered, non-ML owner, no loan
    MlInput in = base();
    in.rosters[2] = {20, 21, 22, 23};
    in.rosters[1] = {21};
    in.rosters[55] = {20, 24};
    in.rosters[3] = {24};
    in.players = {{20, 1, 0, 50}, {21, 1, 0, 50}, {22, 200, 0, 50}, {23, 0, 0, 50}, {24, 2, 0, 50}};
    in.rosters[3] = {24, 20};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded == (std::set<uint32_t>{20, 24}));  // 20: club team 2 and 3, owner 1 not in them; 24: owner 2 not on 2
    // player only on a national team is not a candidate
    MlInput n = base();
    n.rosters[55] = {30};
    n.players = {{30, 1, 0, 50}};
    CHECK(build_ml_squads(n).loaded.empty());
  }
  {  // expiry: loan_end < ml_date returns to owner, leaves other club rosters, national kept
    MlInput in = base();
    in.rosters[2] = {40, 41};
    in.rosters[55] = {40};
    in.rosters[1] = {99};
    in.players = {{40, 1, 20200731, 50}, {41, 1, 20200801, 50}};
    const auto r = build_ml_squads(in);
    CHECK(r.loaded.size() == 2 && r.returned == (std::set<uint32_t>{40}));
    CHECK(!has(r, 2, 40) && has(r, 55, 40) && has(r, 1, 40) && r.rosters.at(1).back() == 40);
    CHECK(has(r, 2, 41) && !has(r, 1, 41));
  }
  std::printf(fails ? "FAILED\n" : "ml_squads ok\n");
  return fails ? 1 : 0;
}
