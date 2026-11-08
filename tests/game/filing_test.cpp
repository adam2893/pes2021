// Match filing draws on synthetic tables (no game data): the draw order and bounds of PickMatchSlot and PickVenue.
// The replay against the game's draws and records is in ml_day_replay (probe 40 day 175, spans 1 and 6).
#include <cstdio>

#include "competition/filing.h"

using namespace pes::competition;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++fails; } } while (0)
using V = std::vector<uint32_t>;

int main() {
  KickoffTable kt;
  KickoffRow row;
  row.id = 7;
  row.share = 50;
  row.lists[0x70] = {1900};
  row.lists[0x80] = {1500, 2030};
  row.lists[0xF0] = {2105};
  kt.rows.push_back(row);
  kt.aliases.push_back({7, {1031}});
  std::vector<uint32_t> bounds;
  Xorshift128 rng;
  rng.s = {1, 2, 3, 4};
  rng.trace = &bounds;
  CHECK(kt.find(7) && kt.find(1031) == kt.find(7) && !kt.find(8));
  Slot s = pick_match_slot(kt, 1031, 1, 0, rng);  // alias row, league type: Below(100) then the list
  CHECK(bounds.size() == 2 && bounds[0] == 100 && (bounds[1] == 1 || bounds[1] == 2));
  CHECK((s.hour == 19 && s.minute == 0 && s.night) || (s.hour == 15 && !s.night) || (s.hour == 20 && s.minute == 30 && s.night));
  bounds.clear();
  s = pick_match_slot(kt, 7, 3, 0x35, rng);  // type 3: no share draw, the round's list
  CHECK(bounds == V({1}) && s.hour == 21 && s.minute == 5 && s.night);
  bounds.clear();
  s = pick_match_slot(kt, 7, 3, 0x2E, rng);  // empty list: Below(2), 15:00 or 19:00
  CHECK(bounds == V({2}) && s.minute == 0 && (s.hour == 15 || s.hour == 19) && s.night == (s.hour == 19));
  bounds.clear();
  s = pick_match_slot(kt, 99, 3, 0x35, rng);  // no row: same
  CHECK(bounds == V({2}));

  VenueData vd;
  vd.stadiums = {13, 15, 29, 0x1D, 5};
  vd.pairs = {{13, 100, 10}, {15, 100, 10}, {29, 100, 10}, {5, 70, 100}, {0x1E, 100, 10}, {77, 100, 10}};
  VenueFixed vf;
  VenueReg r;
  r.found = true; r.type = 1; r.kind = 100; r.resolved_id = 105; r.resolved_kind = 100;
  CHECK(venue_needed(r, 0, 2));
  bounds.clear();
  pick_venue(vd, vf, r, 105, 0, 1, 2, -1, -1, rng);   // stadium 0x1E and the unknown 77 drop out: 3 x 10
  CHECK(bounds == V({30}));
  bounds.clear();
  pick_venue(vd, vf, r, 105, 0, 1, 2, 13, -1, rng);   // the home team's stadium goes
  CHECK(bounds == V({20}));
  bounds.clear();
  pick_venue(vd, vf, r, 105, 0, 1, 2, 13, 15, rng);   // both own stadiums removed
  CHECK(bounds == V({10}));
  bounds.clear();
  pick_venue(vd, vf, r, 105, 0, 0x1E4000, 2, -1, -1, rng);  // team type 0x79 drops stadium 1 instead of 0x1E; 0x1E stays (not in the table's stadiums)
  CHECK(bounds == V({30}));
  VenueReg f;  // a final-only regulation kind (0x46): venue only in round 0x35
  f.found = true; f.type = 3; f.kind = 0x46; f.resolved_id = 83; f.resolved_kind = 70;
  CHECK(!venue_needed(f, 0x2E, 0) && venue_needed(f, 0x35, 2));
  bounds.clear();
  CHECK(pick_venue(vd, vf, f, 83, 0x35, kInvalidTeamHandle, kInvalidTeamHandle, -1, -1, rng) == 5 && bounds == V({100}));
  VenueReg g;  // no pairs for the kind: the default stadium 0x1D alone
  g.found = true; g.type = 3; g.kind = 0x6F; g.resolved_id = 159; g.resolved_kind = 111;
  bounds.clear();
  CHECK(venue_needed(g, 0x35, 2) && !venue_needed(g, 0x35, 0));
  CHECK(pick_venue(vd, vf, g, 159, 0x35, kInvalidTeamHandle, kInvalidTeamHandle, -1, -1, rng) == 0x1D && bounds == V({1}));
  std::printf(fails ? "FAILED\n" : "filing ok\n");
  return fails ? 1 : 0;
}
