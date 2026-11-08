// Match filing draws on synthetic tables (no game data): the draw order and bounds of PickMatchSlot and PickVenue.
// The replay against the game's draws and records is in ml_day_replay (probe 40 day 175, spans 1 and 6).
#include <algorithm>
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

  // ---- venue_needed, branch by branch (Competition_Match_VenueNeeded 0x14154FC70). need(type, kind, parent, round, leg).
  auto need = [](int type, int kind, int parent, int round, int leg) {
    VenueReg q;
    q.found = true; q.type = type; q.kind = kind; q.parent = parent;
    return venue_needed(q, round, leg);
  };
  CHECK(!venue_needed(VenueReg{}, 0x35, 2));                                  // regulation not in the table
  CHECK(need(2, 1, -1, 0, 0) && need(2, 0x67, 0x3F, 0, 0));                   // type 2: always, before the kind is read
  CHECK(need(1, 0x1B, -1, 0, 0) && need(1, 0x21, -1, 0, 0) && need(1, 0x24, -1, 0, 0));
  CHECK(!need(1, 0x20, -1, 0, 0) && !need(1, 0x25, -1, 0, 0));                // 0x21..0x24 only
  CHECK(!need(3, 0x67, -1, 0x35, 2));                                         // 0x67 never, even a single-leg final
  CHECK(need(1, 100, -1, 0, 0) && need(1, 0x65, -1, 0, 0) && need(1, 0x66, -1, 0, 0));
  CHECK(need(3, 0x36, 0x3F, 0x35, 0) && !need(3, 0x36, -1, 0x34, 2));         // kind 0x36: the final only, any parent
  CHECK(need(3, 0x46, -1, 0x35, 0) && !need(3, 0x46, -1, 0x34, 2) && !need(3, 0x46, 0x3F, 0x35, 2));  // 0x46: final, unless parent 0x3F
  CHECK(need(3, 80, -1, 0x2E, 2) && !need(3, 80, -1, 0x2E, 0) && !need(3, 80, -1, 0x2E, 1));  // other type 3: single-leg tag only
  CHECK(!need(3, 80, 0x3F, 0x2E, 2));                                         // parent 0x3F switches that off
  CHECK(!need(3, 0x47, -1, 0x35, 2) && !need(3, 0x48, -1, 0x35, 2));          // kinds 0x47 and 0x48 are excluded
  CHECK(!need(1, 80, -1, 0x35, 2) && !need(5, 80, -1, 0x35, 2));              // other types: no venue

  // ---- fixed venues (Competition_Match_FixedFinalVenue 0x14154E6C0) through pick_venue.
  VenueData fd;
  fd.stadiums = {2, 3, 4, 5, 6, 7, 8, 9, 0xF, 0x13, 0x14, 0x1D, 0x2A, 0x37, 0x46, 0x47, 0x53, 13};
  fd.pairs = {{13, 70, 5}};
  VenueFixed ff;
  ff.pick4 = {2, 3, 4, 5};
  ff.pick3 = {7, 8, 9};
  auto fixed = [&](int reg, int resolved, int round, size_t draws) {
    VenueReg q;
    q.found = true; q.type = 3; q.kind = 70; q.resolved_id = resolved; q.resolved_kind = 70;
    bounds.clear();
    const int id = pick_venue(fd, ff, q, reg, round, kInvalidTeamHandle, kInvalidTeamHandle, -1, -1, rng);
    CHECK(bounds.size() == draws);
    return id;
  };
  struct Fin { int reg, stadium; };
  for (Fin f : {Fin{10, 0xF}, {0x17, 5}, {0x1A, 0x1D}, {0x18, 6}, {0x1B, 0x47}, {0x1C, 0x37}, {0x89, 0x2A}, {0x8E, 0x14}, {0xA4, 0x13}}) {
    CHECK(fixed(f.reg, f.reg, 0x35, 0) == f.stadium);                          // the final: fixed, no draw
    CHECK(fixed(f.reg, f.reg, 0x34, 1) == 13 && bounds == V({5}));             // any other round: the weighted pick
  }
  CHECK(fixed(0x59, 0x59, 0x2E, 0) == 6 && fixed(0x59, 0x59, 0x35, 0) == 6);   // reg 0x59: stadium 6 in every round
  CHECK(fixed(0x18, 0x18, 0x2E, 1) == 13);                                     // 0x18 is a final-only rule, unlike 0x59
  {
    Xorshift128 ref = rng;
    ref.trace = nullptr;
    const uint32_t i = ref.below(4);
    CHECK(fixed(0x29, 0x29, 0x2E, 1) == ff.pick4[i] && bounds == V({4}));      // resolved 0x29: Below(4) in the first table, any round
    ref = rng;
    ref.trace = nullptr;
    const uint32_t j = ref.below(4);
    CHECK(fixed(10, 0x29, 0x35, 1) == ff.pick4[j]);                            // the resolved regulation wins over the final rule of reg 10
    ref = rng;
    ref.trace = nullptr;
    const uint32_t k = ref.below(3);
    CHECK(fixed(0x2A, 0x2A, 0x33, 1) == ff.pick3[k] && bounds == V({3}));      // resolved 0x2A, round 0x33: Below(3) in the second table
  }
  CHECK(fixed(0x2A, 0x2A, 0x2E, 0) == 0x46);
  CHECK(fixed(0x2A, 0x2A, 0x34, 0) == 0x53 && fixed(0x2A, 0x2A, 0x35, 0) == 0x53);
  CHECK(fixed(0x2A, 0x2A, 0x30, 1) == 13);                                     // other rounds of 0x2A are not fixed
  CHECK(fixed(0x2A, 0x2A, 0x35, 0) == 0x53 && fixed(0x1B, 0x2A, 0x35, 0) == 0x53);  // resolved 0x2A before the reg's own final
  fd.stadiums.erase(std::find(fd.stadiums.begin(), fd.stadiums.end(), 0x47));
  CHECK(fixed(0x1B, 0x1B, 0x35, 0) == 0x1D);                                  // a fixed stadium that does not exist: 0x1D
  ff.pick4[0] = 0;
  {
    Xorshift128 ref = rng;
    ref.trace = nullptr;
    const uint32_t i = ref.below(4);
    CHECK(fixed(0x29, 0x29, 0x35, 1) == (i == 0 ? 0x1D : ff.pick4[i]));        // a table entry 0 is not a stadium: 0x1D
  }

  // ---- team types 0x79 and 0x77 in the candidate rule (Competition_Venue_CandidatePairs and the filter in PickVenue).
  // Stadium 1 weighs 1, 0x1E weighs 2, 13 weighs 4. Handles: type = handle >> 14 (0x79 -> 0x1E4000, 0x77 -> 0x1DC000).
  VenueData td;
  td.stadiums = {1, 0x1E, 13, 0x1D};
  td.pairs = {{1, 70, 1}, {0x1E, 70, 2}, {13, 70, 4}};
  VenueReg tr;
  tr.found = true; tr.type = 3; tr.kind = 70; tr.resolved_id = 83; tr.resolved_kind = 70;
  const uint32_t t79 = 0x1E4000 | 5, t77 = 0x1DC000 | 9, plain = 0x3000 | 1;
  auto count = [&](uint32_t home, uint32_t away, int hs, int as) {
    bounds.clear();
    const int id = pick_venue(td, vf, tr, 83, 0x2E, home, away, hs, as, rng);
    return std::make_pair(bounds.empty() ? 0u : bounds[0], id);
  };
  CHECK(count(plain, plain, -1, -1).first == 5);       // 0x1E out (pairs rule), 1 + 4
  CHECK(count(t79, plain, -1, -1).first == 6);         // home 0x79: pairs drop stadium 1 instead of 0x1E: 2 + 4
  CHECK(count(plain, t79, -1, -1).first == 4);         // away 0x79: 0x1E out by the pairs rule, 1 out by the filter
  CHECK(count(t79, t79, -1, -1).first == 6);           // both 0x79: the same as the home alone
  CHECK(count(t77, plain, -1, -1).first == 5);         // 0x77 removes 0x1E only, already gone
  CHECK(count(plain, t77, -1, -1).first == 5);
  CHECK(count(t79, t77, -1, -1).first == 4);           // home 0x79 keeps 0x1E in the pairs; the 0x77 away side takes it out
  CHECK(count(t77, t79, -1, -1) == std::make_pair(4u, 13));  // 0x79 away: stadium 1 out; only 13 is left
  CHECK(count(plain, plain, 13, -1) == std::make_pair(1u, 1));  // a side's own stadium goes: only stadium 1 is left
  CHECK(count(plain, plain, 13, 1) == std::make_pair(0u, 0x1D));  // nothing left: 0x1D without a draw

  // ---- the 0x1D fallback.
  VenueData nd = td;
  nd.pairs = {{1, 99, 3}, {0x1E, 70, 2}};              // no pair of kind 70 survives: 0x1E is dropped, kind 99 is another kind
  CHECK(pick_venue(nd, vf, tr, 83, 0x2E, plain, plain, -1, -1, rng) == 0x1D && bounds == V({1}));  // candidate list {0x1D}: Below(1)
  bounds.clear();
  CHECK(pick_venue(nd, vf, tr, 83, 0x2E, plain, plain, 0x1D, -1, rng) == 0x1D && bounds.empty());  // 0x1D is a side's stadium: no draw
  bounds.clear();
  nd.stadiums = {1, 13};
  CHECK(pick_venue(nd, vf, tr, 83, 0x2E, plain, plain, -1, -1, rng) == 0x1D && bounds.empty());    // 0x1D does not exist: no draw, still 0x1D
  bounds.clear();
  nd.pairs = {{77, 70, 3}, {13, 70, 0}};               // pairs exist but none usable (unknown stadium, weight 0): no 0x1D candidate
  CHECK(pick_venue(nd, vf, tr, 83, 0x2E, plain, plain, -1, -1, rng) == 0x1D && bounds.empty());
  nd.pairs = {{0, 70, 3}};                             // stadium 0 is not a stadium
  CHECK(pick_venue(nd, vf, tr, 83, 0x2E, plain, plain, -1, -1, rng) == 0x1D && bounds.empty());
  std::printf(fails ? "FAILED\n" : "filing ok\n");
  return fails ? 1 : 0;
}
