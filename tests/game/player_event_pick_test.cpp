// A7 path I stage I2a (docs/a7-path-i-criteria-2026-12-12.md 7.3 items 1 and 4): the player event's club pick and valuation
// (ml/player_event_pick.h) on synthetic Worlds. No game data. These pin the port's static reading (session 121, probable): the order of
// the passes, the draws and the filters; they do not verify the game. A draw outcome is steered by searching for a generator state whose
// next Below(100) < 20 outcomes follow a pattern; the expected values are derived from copies of that generator, never fitted.
//   P1  each PickClubs pass reached alone, with the exact sequence of `below` arguments
//   P2  the need check after each slot; duplicates across passes removed by Finish; the shuffle only above `need`
//   P3  the fill's Below(|C|); an empty C; Finish copies at most five
//   C1  Candidates: excluded clubs (list 0 sellers, list 1 buyers, pending records), the plan-flag mask, the tier tolerance (window end,
//       types 10 / 13 / 18), the bigger-club rule, the fee limit
//   V1  valuation: invalid player, the tracker-entry early exit, club0 invalid / valid base, the draw gate false / true with its draw,
//       the trait factor, the 0.9 cap rule, fee cap not decidable
//   E1  validity: no tracker byte -> valid; with it, the three outcomes
#include <algorithm>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/player_event_pick.h"
#include "ml/user_renewal.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

namespace {

constexpr uint32_t kNone = 0xFFFFFFFFu;
constexpr int kType = 7;            // a plain type: row set per test
constexpr int32_t kCap = 400000;    // the target's entry offer value (the fee cap)
constexpr int32_t kStored = 1000000;
uint32_t H(uint32_t index) { return index | (100u + index) << 14; }  // index 0 = the user club; 1..6 candidate clubs

struct Fixture {
  World w;
  MlTables t;
  std::vector<std::string> issues;
  PickManagerLists lists;
  std::vector<std::array<uint32_t, kPickRecordClubs>> pending;
  Xorshift128 rng;
  std::vector<uint32_t> trace;
  std::map<uint32_t, PlanFacts> facts;  // by team handle; absent = {tier, 0x04}
  int tier = 0;                         // the default plan tier (set to the player's class term)
  std::unique_ptr<pes::scout::DayCalendar> cal;

  explicit Fixture(uint32_t today = make_date(2022, 10, 10)) {
    for (uint32_t i = 0; i < 7; ++i) {
      Team tm;
      tm.handle = H(i);
      tm.kind = 1;
      tm.user = i == 0;
      tm.roster = {i};
      w.teams.push_back(tm);
    }
    w.players.resize(7);
    w.dev.resize(7);
    for (uint32_t i = 0; i < 7; ++i) {
      Player& p = w.players[i];
      p.id30 = 1000 + i;
      p.age = 26;
      p.team0 = H(i);
      p.stored_value = kStored;  // Finance_Player_Value returns the stored value while the stored age is 0
      p.contract_year = 2027;
      p.contract_month = 8;
      p.f144 = 0xFFFF;
    }
    for (Team& tm : w.teams) { tm.search.league_value = {7, 7, 7}; tm.mix_region = {1, 2, 3}; }
    w.manager_club = H(0);
    w.season_month = 7;
    w.date = today;
    w.day = day_of_year(today);
    w.calendar.assign(365, CalendarRow{});
    calendar_add(w, 5, make_date(2023, 8, 31));
    calendar_add(w, 8, make_date(2023, 1, 31));
    calendar_add(w, 5, make_date(2022, 8, 31));  // the table holds both seasons' slots (probe 38 rows: 2020 and 2021); the dated queries need 2022-23's
    // The target (player 0) is a user-squad player with an entry whose offer value is the fee cap.
    Contract pc;
    pc.kind = kContractPlayer;
    pc.subject = 0;
    pc.buyer = H(0);
    pc.offer_value = kCap;
    const uint16_t id = register_contract(w.deals.station, pc, 5);
    w.deals.entries.push_back(reference(*find_contract(w.deals.station, id)));
    w.deals.entries_known = true;
    t.transfers.pe.rows[kType].clubs = 1;
    t.transfers.pe.rows[kType].mask_width = 2;
    t.transfers.pe.rows[kType].lo = 1;
    t.transfers.pe.rows[kType].hi = 5;
    t.development.boost.cls.assign(23, 0);
    t.development.boost.traits.assign(23, {16, 16, 16, 16, 16});
    rng.s = {1, 2, 3, 4};
    rng.trace = &trace;
    rebuild_calendar();
    tier = renewal_player_class_term(w, t.development, 0);
  }
  void seed(Xorshift128 r) { r.trace = &trace; rng = r; }
  void rebuild_calendar() { cal = std::make_unique<pes::scout::DayCalendar>(w, false, issues); }
  void set_today(uint32_t d) { w.date = d; w.day = day_of_year(d); rebuild_calendar(); }
  PickContext ctx() {
    return PickContext{w, t, *cal, rng, lists, pending, issues, [this](uint32_t team, uint32_t) {
                         const auto it = facts.find(team);
                         return it != facts.end() ? it->second : PlanFacts{tier, 0x04};
                       }, w.date};
  }
  PickRecord record() const { PickRecord r; r.player = 0; r.type = kType; r.value = 123456; return r; }
};

// A generator whose next Below(100) < 20 outcomes follow `hits`.
Xorshift128 rng_pattern(const std::vector<bool>& hits) {
  for (uint32_t k = 1; k < 5000000; ++k) {
    Xorshift128 r;
    r.s = {k * 2654435761u | 1u, k ^ 0x9E3779B9u, 12345u + k, 6789u * k + 1u};
    Xorshift128 c = r;
    bool ok = true;
    for (const bool h : hits)
      if ((c.below(100) < 20) != h) { ok = false; break; }
    if (ok) return r;
  }
  std::printf("FAIL no generator for the pattern\n");
  ++fails;
  return {};
}
// A generator whose next Below(10000) is below / not below `limit`.
Xorshift128 rng_below(uint32_t limit, bool lt) {
  for (uint32_t k = 1; k < 5000000; ++k) {
    Xorshift128 r;
    r.s = {k * 2654435761u | 1u, k ^ 0x9E3779B9u, 12345u + k, 6789u * k + 1u};
    Xorshift128 c = r;
    if ((c.below(10000) < limit) == lt) return r;
  }
  std::printf("FAIL no generator for the bound\n");
  ++fails;
  return {};
}

using V = std::vector<uint32_t>;

void passes() {
  {  // P1 pass A alone: two candidates hold the user club's id in league handle slot 0; draws only for them
    Fixture f;
    f.t.transfers.pe.rows[kType].clubs = 2;
    f.w.teams[1].search.league_slot[0] = H(0);
    f.w.teams[2].search.league_slot[0] = H(0);
    f.seed(rng_pattern({true, true}));
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100, 100}));
    CHECK(r.clubs[0] == H(1) && r.clubs[1] == H(2) && r.clubs[2] == kNone);
  }
  {  // P1 pass B alone: the user club's link slot 1 holds club 5 (id compared only)
    Fixture f;
    f.w.teams[0].search.link_a[1] = H(5);
    f.seed(rng_pattern({true}));
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100}));
    CHECK(r.clubs[0] == H(5));
  }
  {  // P1 pass C alone: only club 3 has the league value of the user club's league (none = 0xFFFFFFFF here), in slot 0
    Fixture f;
    f.w.teams[3].search.league_value[0] = kNone;
    f.seed(rng_pattern({true}));
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100}));
    CHECK(r.clubs[0] == H(3));
  }
  {  // P1 pass D alone: club 4's squad-mix region 1 is the player's region
    Fixture f;
    f.w.players[0].f144 = 9;
    f.w.teams[4].mix_region[1] = 9;
    f.seed(rng_pattern({true}));
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100}));
    CHECK(r.clubs[0] == H(4));
  }
  {  // P1 a failed draw keeps the candidate out and the next pass is reached: pass A draw misses, pass B hits
    Fixture f;
    f.w.teams[1].search.league_slot[2] = H(0);
    f.w.teams[0].search.link_a[0] = H(2);
    f.seed(rng_pattern({false, true}));
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100, 100}));
    CHECK(r.clubs[0] == H(2));
  }
  {  // P2 the need check after each slot, duplicates across slots removed by Finish: need 2; club 1 holds the id in slots 0 and 1, club 2 in
     // slot 1, club 3 in slot 2. Slot 0: one draw (club 1); slot 1: two (clubs 1, 2) -> three picks >= need -> Finish; slot 2 never runs.
    Fixture f;
    f.t.transfers.pe.rows[kType].clubs = 2;
    f.w.teams[1].search.league_slot[0] = H(0);
    f.w.teams[1].search.league_slot[1] = H(0);
    f.w.teams[2].search.league_slot[1] = H(0);
    f.w.teams[3].search.league_slot[2] = H(0);
    f.seed(rng_pattern({true, true, true}));
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100, 100, 100}));  // no shuffle: two clubs remain after the unique, equal to need
    CHECK(r.clubs[0] == H(1) && r.clubs[1] == H(2) && r.clubs[2] == kNone);
  }
  {  // P2 the shuffle only above `need`: three picks, need 1: Random_ShuffleMsvc takes two steps, the first club is the shuffled one's
    Fixture f;
    f.w.teams[1].search.league_slot[0] = H(0);
    f.w.teams[2].search.league_slot[0] = H(0);
    f.w.teams[3].search.league_slot[0] = H(0);
    f.seed(rng_pattern({true, true, true}));
    Xorshift128 model = f.rng;
    model.trace = nullptr;
    for (int i = 0; i < 3; ++i) model.below(100);
    V sorted{H(1), H(2), H(3)};
    pes::competition::shuffle_msvc(sorted, model);
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{100, 100, 100, 0, 0}));
    CHECK(r.clubs[0] == sorted[0] && r.clubs[1] == kNone);
  }
  {  // P3 the fill: no pass matches, need 2: two Below(|C|) draws, the picks index C in the all-clubs order
    Fixture f;
    f.t.transfers.pe.rows[kType].clubs = 2;
    Xorshift128 model = f.rng;
    model.trace = nullptr;
    const uint32_t i1 = model.below(6), i2 = model.below(6);
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK((f.trace == V{6, 6}));
    if (i1 != i2) {
      CHECK(r.clubs[0] == H(1 + std::min(i1, i2)) && r.clubs[1] == H(1 + std::max(i1, i2)));  // sorted by team index by Finish
    } else {
      CHECK(r.clubs[0] == H(1 + i1) && r.clubs[1] == kNone);  // the duplicate is removed and nothing refills it
    }
  }
  {  // P3 an empty C: every club excluded; the record keeps its invalid clubs, no draw
    Fixture f;
    for (uint32_t i = 1; i < 7; ++i) f.pending.push_back({H(i), kNone, kNone, kNone, kNone});
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(pick_clubs(c, r));
    CHECK(f.trace.empty());
    CHECK(r.clubs[0] == kNone);
  }
  {  // P3 Finish copies at most five (and min(need, |P|)): eight distinct picks, need 7
    Fixture f;
    PickRecord r = f.record();
    V p;
    for (uint32_t i = 0; i < 8; ++i) p.push_back((i * 3 + 1) | (50u + i) << 14);
    Xorshift128 model = f.rng;
    model.trace = nullptr;
    V expect = p;
    std::sort(expect.begin(), expect.end(), [](uint32_t a, uint32_t b) { return (a & 0x3FFF) < (b & 0x3FFF); });
    pes::competition::shuffle_msvc(expect, model);
    finish_pick(p, 7, r, f.rng);
    for (size_t i = 0; i < 5; ++i) CHECK(r.clubs[i] == expect[i]);
    PickRecord r2 = f.record();
    finish_pick({H(2), H(2), H(1)}, 4, r2, f.rng);  // duplicates removed, fewer than need: no shuffle, sorted by index
    CHECK(r2.clubs[0] == H(1) && r2.clubs[1] == H(2) && r2.clubs[2] == kNone);
  }
}

void candidates() {
  Fixture base;
  const int pt = base.tier;
  {  // C1 all clubs pass: the all-clubs list's order, the user club left out
    Fixture f;
    PickRecord r = f.record();
    PickContext c = f.ctx();
    const auto C = pick_candidates(c, r);
    CHECK(C && *C == (V{H(1), H(2), H(3), H(4), H(5), H(6)}));
    CHECK(f.lists.all_built && f.lists.excluded_built);
  }
  {  // C1 excluded: a list-0 slot's TeamContract seller, a list-1 slot's buyer, a pending record's clubs
    Fixture f;
    auto slot_with = [&](uint32_t seller, uint32_t buyer) {
      Contract tc;
      tc.kind = kContractTeam;
      tc.subject = seller;
      tc.buyer = buyer;
      tc.player = 0;
      const uint16_t id = register_contract(f.w.deals.station, tc, 1);
      TrackerSlot s;
      s.negotiations.push_back(Negotiation{{Round{id, 1, kDateInvalid, kDateInvalid}}});
      return s;
    };
    f.w.deals.lists[0].push_back(slot_with(H(2), H(0)));
    f.w.deals.lists[1].push_back(slot_with(H(0), H(3)));
    f.pending.push_back({H(4), kNone, kNone, kNone, kNone});
    PickRecord r = f.record();
    PickContext c = f.ctx();
    const auto C = pick_candidates(c, r);
    CHECK(C && *C == (V{H(1), H(5), H(6)}));
    // append_excluded (Roll's hit order) only matters once the list is built: clubs of a hit join it
    PickRecord hit = f.record();
    hit.clubs[0] = H(1);
    hit.clubs[1] = H(6);
    append_excluded(f.lists, hit);
    const auto C2 = pick_candidates(c, r);
    CHECK(C2 && *C2 == (V{H(5)}));
    reset_manager_lists(f.lists);
    CHECK(f.lists.all.empty() && f.lists.excluded.empty() && !f.lists.all_built);
  }
  {  // C1 the manager's list: clubs without a squad, with more than 30, related to or the parent of the user club, ids 0x136B / 0x1409
    Fixture f;
    f.w.teams[1].roster.clear();
    f.w.teams[2].roster.assign(31, 2);
    f.w.teams[3].search.related[1] = H(0);
    f.w.teams[0].parent = H(4);
    f.w.teams[5].non_club = true;
    f.w.teams[6].roster.assign(30, 6);  // 30 players: kept
    PickContext c = f.ctx();
    CHECK(manager_all_clubs(c) == (V{H(6)}));
    Fixture g;
    g.w.teams[1].handle = 1u | 0x136Bu << 14;
    g.w.teams[2].handle = 2u | 0x1409u << 14;
    PickContext c2 = g.ctx();
    CHECK(manager_all_clubs(c2) == (V{H(3), H(4), H(5), H(6)}));
  }
  {  // C1 plan flags against the row's mask (bits 0..mask_width): 0x08 is outside bits 0..2, 0x04 inside
    Fixture f;
    f.facts[H(1)] = {pt, 0x08};
    f.facts[H(2)] = {pt, 0x04};
    f.facts[H(3)] = {pt, 0x00};
    f.facts[H(4)] = {pt, 0x88 | 0x02};
    f.t.transfers.pe.rows[kType].mask_width = 2;
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(*pick_candidates(c, r) == (V{H(2), H(4), H(5), H(6)}));
    Fixture g;
    g.t.transfers.pe.rows[kType].mask_width = 3;
    g.facts[H(1)] = {pt, 0x08};
    PickContext c2 = g.ctx();
    CHECK(pick_candidates(c2, r)->front() == H(1));
  }
  {  // C1 tier tolerance: 1 on an ordinary day, 2 on a window-end day (event 5 today) or for types 10 / 13 / 18
    Fixture f;
    f.facts[H(1)] = {pt + 1, 0x04};
    f.facts[H(2)] = {pt + 2, 0x04};
    f.facts[H(3)] = {pt - 1, 0x04};
    f.facts[H(4)] = {pt - 2, 0x04};
    f.facts[H(5)] = {pt + 3, 0x04};
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(*pick_candidates(c, r) == (V{H(1), H(3), H(6)}));
    for (const int type : {10, 13, 18}) {
      Fixture g;
      g.t.transfers.pe.rows[type] = g.t.transfers.pe.rows[kType];
      g.facts = f.facts;
      PickRecord rr = g.record();
      rr.type = type;
      PickContext cc = g.ctx();
      CHECK(*pick_candidates(cc, rr) == (V{H(1), H(2), H(3), H(4), H(6)}));
    }
    Fixture h;
    h.facts = f.facts;
    calendar_add(h.w, 5, make_date(2022, 10, 10));  // event 5 today: Calendar_DayIsWindowEnd
    PickContext c3 = h.ctx();
    CHECK(*pick_candidates(c3, r) == (V{H(1), H(2), H(3), H(4), H(6)}));
  }
  {  // C1 the bigger-club rule (row float +0x14 > 0): the plan tier must exceed the user club's ranking byte, 9 needs 9
    Fixture f;
    f.w.players[0].w13c = 1;  // state nibble 1: the class term does not read the user club's ranking byte
    f.w.dev[0].f[0x30] = 7;
    f.tier = renewal_player_class_term(f.w, f.t.development, 0);
    f.t.transfers.pe.rows[kType].gate = 0.2f;  // the valuation's draw gate stays closed: club0 is invalid, so its fee is 0 and the cap is positive
    const int p1 = f.tier;
    f.w.club_rank_byte[H(0)] = p1 - 1;
    f.facts[H(1)] = {p1, 0x04};      // tier above the ranking byte: in
    f.facts[H(2)] = {p1 - 1, 0x04};  // equal: out
    f.facts[H(3)] = {p1 + 1, 0x04};  // in (within tolerance 1)
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(*pick_candidates(c, r) == (V{H(1), H(3), H(4), H(5), H(6)}));
    CHECK(f.trace.empty());
    // The user club's ranking byte 9 needs a plan tier of 9 or more. The class term follows the ranking byte of the player's own club (the
    // user club), so a state-0 class-7 player gives 8 here, within tolerance 1 of tier 9.
    Fixture g;
    g.w.dev[0].f[0x30] = 7;
    g.w.club_rank_byte[H(0)] = 9;
    g.t.transfers.pe.rows[kType].gate = 0.2f;
    const int p9 = renewal_player_class_term(g.w, g.t.development, 0);
    CHECK(p9 == 8);
    g.facts[H(1)] = {9, 0x04};  // 9: in
    for (uint32_t i = 2; i < 7; ++i) g.facts[H(i)] = {8, 0x04};  // below 9: out (ranking byte 9 needs tier >= 9)
    PickContext c2 = g.ctx();
    CHECK(*pick_candidates(c2, r) == (V{H(1)}));
  }
  {  // C1 the fee limit: team +0x648 <= 0 or >= the valuation (club0 invalid: the stored value x the row factor, capped by the cap)
    Fixture f;
    f.t.transfers.pe.rows[kType].value_factor = 1.0f;
    PickRecord r = f.record();
    PickContext c0 = f.ctx();
    const int32_t value = *event_valuation(c0, r);
    CHECK(value > 1);
    f.w.teams[1].search.w648 = value;      // equal: in
    f.w.teams[2].search.w648 = value + 1;  // above: in
    f.w.teams[3].search.w648 = value - 1;  // below: out
    f.w.teams[4].search.w648 = 0;          // none: in
    f.w.teams[5].search.w648 = -3;         // none: in
    PickContext c = f.ctx();
    CHECK(*pick_candidates(c, r) == (V{H(1), H(2), H(4), H(5), H(6)}));
  }
}

void valuation() {
  const int32_t base = kStored;
  {  // V1 an invalid player gives 0
    Fixture f;
    PickRecord r = f.record();
    r.player = 99;
    PickContext c = f.ctx();
    CHECK(event_valuation(c, r) == 0);
  }
  {  // V1 club0 invalid, no draw gate: trunc(value x row factor), then the cap rule: the cap (400000) is below the value -> 0.9 x cap
    Fixture f;
    f.t.transfers.pe.rows[kType].value_factor = 1.1f;
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(event_valuation(c, r) == int32_t(float(kCap) * 0.9f));
    CHECK(f.trace.empty());
    CHECK(std::find_if(f.issues.begin(), f.issues.end(), [](const std::string& s) { return s.find("scene 71") != std::string::npos; }) != f.issues.end());
  }
  {  // V1 the cap rule: a cap above the value leaves the value; a cap equal to it counts (<=)
    Fixture f;
    f.t.transfers.pe.rows[kType].value_factor = 0.3f;
    PickRecord r = f.record();
    PickContext c = f.ctx();
    const int32_t v = int32_t(float(base) * 0.3f);
    CHECK(v == 300000 || v == 299999);
    CHECK(event_valuation(c, r) == v);
    f.w.deals.station.contracts[0].offer_value = v;  // the entry's offer value is the cap
    CHECK(event_valuation(c, r) == int32_t(float(v) * 0.9f));
    f.w.deals.station.contracts[0].offer_value = 0;  // cap 0: untouched
    CHECK(event_valuation(c, r) == v);
  }
  {  // V1 club0 valid: Transfer_OfferFee (flags 0x02 give g 1.5; the league and ranking terms are 1 / 0), x row factor
    Fixture f;
    f.t.transfers.pe.rows[kType].value_factor = 1.0f;
    f.w.deals.station.contracts[0].offer_value = 0;
    f.facts[H(0)] = {0, 0x02};
    PickRecord r = f.record();
    r.clubs[0] = H(2);
    PickContext c = f.ctx();
    CHECK(event_valuation(c, r) == int32_t(1.5f * float(base)));
    f.facts[H(0)] = {0, 0x00};  // no flags: g = 1
    CHECK(event_valuation(c, r) == base);
    f.t.transfers.pe.rows[kType].fee_arg = true;  // the loan argument (types 4 and 20): x 0.3
    CHECK(event_valuation(c, r) == int32_t(float(base) * 0.3f));
    CHECK(f.trace.empty());
  }
  {  // V1 the tracker-entry early exit: state != 0 and (event 8 passed or event 5 not passed) -> 0
    Fixture f(make_date(2022, 10, 10));  // season 2022-23: event 5 (31 Aug) passed, event 8 (31 Jan) not
    f.t.transfers.pe.rows[kType].value_factor = 1.0f;
    f.w.deals.station.contracts[0].offer_value = 0;
    f.w.deals.entry_state[0] = 1;
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(event_valuation(c, r) == base);  // not early
    f.set_today(make_date(2022, 8, 10));   // event 5 not passed (the context holds the calendar: make a new one)
    PickContext c2 = f.ctx();
    CHECK(event_valuation(c2, r) == 0);
    f.set_today(make_date(2023, 3, 10));   // event 8 passed
    PickContext c3 = f.ctx();
    CHECK(event_valuation(c3, r) == 0);
    f.w.deals.entry_state[0] = 0;          // state 0: not early
    CHECK(event_valuation(c3, r) == base);
  }
  {  // V1 the trait factor: phase 3 holding trait 13 in its first five -> x 1.3f; no trait 13, phase 0 or phase 23 -> 1.0
    Fixture f;
    f.t.transfers.pe.rows[kType].value_factor = 1.0f;
    f.w.deals.station.contracts[0].offer_value = 0;
    f.w.dev[0].phase = 3;
    f.t.development.boost.traits[3] = {16, 13, 16, 16, 16};
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(event_valuation(c, r) == int32_t(float(base) * 1.3f));
    f.t.development.boost.traits[3] = {16, 12, 16, 16, 16};
    CHECK(event_valuation(c, r) == base);
    f.t.development.boost.traits[3] = {13, 13, 13, 13, 13};
    f.w.dev[0].phase = 0;
    CHECK(event_valuation(c, r) == base);
    f.w.dev[0].phase = 23;
    CHECK(event_valuation(c, r) == base);
    f.t.development.boost.traits.clear();  // not loaded: unsupported, reported
    f.issues.clear();
    CHECK(!event_valuation(c, r) && !f.issues.empty());
  }
  {  // V1 the draw gate: row +0x14 below 0.0001 -> no draw even when every other test holds
    Fixture f;
    f.t.transfers.pe.rows[kType].gate = 0.00005f;
    f.w.club_rank_byte[H(2)] = 9;
    f.w.renewal_setting = 3;
    PickRecord r = f.record();
    r.clubs[0] = H(2);
    PickContext c = f.ctx();
    event_valuation(c, r);
    CHECK(f.trace.empty());
  }
  {  // V1 the draw gate false on each remaining test: cap 0, fee below the cap, ranking, setting <= 2: no draw
    auto build = [](Fixture& f) {
      f.t.transfers.pe.rows[kType].gate = 0.1f;
      f.t.transfers.pe.rows[kType].value_factor = 1.0f;
      f.w.deals.station.contracts[0].offer_value = 5000;  // below the fee (stored value): the fee test holds
      f.w.club_rank_byte[H(2)] = 9;
      f.w.renewal_setting = 3;
      f.facts[H(0)] = {0, 0x00};
    };
    PickRecord r;
    for (int k = 0; k < 5; ++k) {
      Fixture f;
      build(f);
      r = f.record();
      r.clubs[0] = H(2);
      if (k == 0) f.w.deals.station.contracts[0].offer_value = 0;       // cap 0
      if (k == 1) f.w.deals.station.contracts[0].offer_value = 2000000;  // fee (1000000) below the cap
      if (k == 2) { f.w.club_rank_byte[H(2)] = 4; f.w.club_rank_byte[H(0)] = 4; }  // not 9 and the user's byte not below
      if (k == 3) f.w.renewal_setting = 2;
      if (k == 4) r.clubs[0] = kNone;  // club0 invalid: the fee is 0, below the cap
      PickContext c = f.ctx();
      event_valuation(c, r);
      CHECK(f.trace.empty());
    }
  }
  {  // V1 the draw gate true: one Below(10000) against trunc(0.1f x 10000) = 1000. Hit: min(record +36, cap); miss: the trait branch
    auto build = [](Fixture& f) {
      f.t.transfers.pe.rows[kType].gate = 0.1f;
      f.t.transfers.pe.rows[kType].value_factor = 1.0f;
      f.w.deals.station.contracts[0].offer_value = 5000;
      f.w.club_rank_byte[H(2)] = 9;
      f.w.renewal_setting = 3;
      f.facts[H(0)] = {0, 0x00};
    };
    {
      Fixture f;
      build(f);
      f.seed(rng_below(1000, true));
      PickRecord r = f.record();
      r.clubs[0] = H(2);
      r.value = 3000;
      PickContext c = f.ctx();
      CHECK(event_valuation(c, r) == 3000);  // min(3000, 5000)
      CHECK((f.trace == V{10000}));
      f.seed(rng_below(1000, true));
      f.trace.clear();
      r.value = 9000;
      CHECK(event_valuation(c, r) == 5000);  // min(9000, 5000)
    }
    {
      Fixture f;
      build(f);
      f.seed(rng_below(1000, false));
      PickRecord r = f.record();
      r.clubs[0] = H(2);
      r.value = 3000;
      PickContext c = f.ctx();
      CHECK(event_valuation(c, r) == int32_t(float(5000) * 0.9f));  // the value (1000000) is above the cap 5000 -> 0.9 x cap
      CHECK((f.trace == V{10000}));
    }
    {
      Fixture f;  // story scene 71 shown for this player: the cap itself, before the gate and without its draw; for another player as before
      build(f);
      PickRecord r = f.record();
      r.clubs[0] = H(2);
      r.value = 3000;
      f.w.scenes.resize(kSceneCount);
      SceneRecord& scene = f.w.scenes[71];
      scene.state = SceneRecord::Shown;
      scene.player = uint64_t(f.w.players[r.player].id30) << 32 | r.player;
      PickContext c = f.ctx();
      CHECK(event_valuation(c, r) == 5000 && f.trace.empty() && f.issues.empty());
      scene.state = SceneRecord::SiblingShown;
      f.seed(rng_below(1000, true));
      CHECK(event_valuation(c, r) == 3000 && f.trace.size() == 1);
      scene.state = SceneRecord::Shown;
      scene.player ^= 1ull << 32;
      f.seed(rng_below(1000, true));
      CHECK(event_valuation(c, r) == 3000);
    }
    {
      Fixture f;  // the user ranking byte below the club's (not 9)
      build(f);
      f.w.club_rank_byte[H(2)] = 6;
      f.w.club_rank_byte[H(0)] = 5;
      f.seed(rng_below(1000, true));
      PickRecord r = f.record();
      r.clubs[0] = H(2);
      r.value = 3000;
      PickContext c = f.ctx();
      CHECK(event_valuation(c, r) == 3000 && f.trace.size() == 1);
    }
  }
  {  // V1 the fee cap not decidable (a dump-loaded World): nullopt, reported, no draw
    Fixture f;
    f.w.deals.entries_known = false;
    PickRecord r = f.record();
    PickContext c = f.ctx();
    CHECK(!event_valuation(c, r));
    CHECK(!f.issues.empty() && f.trace.empty());
    CHECK(!pick_candidates(c, r));
    CHECK(!pick_clubs(c, r));
  }
}

void validity() {
  Fixture f;
  f.t.transfers.pe.rows[kType].value_factor = 1.0f;
  PickRecord r = f.record();
  PickContext c = f.ctx();
  CHECK(event_valid(c, r) == true && f.trace.empty());  // no tracker byte: valid, no valuation
  // With the byte: valuation o (club0 invalid: min-capped value 0.9 x cap = 360000), v = the stored value 1000000, cap 400000.
  CHECK(event_valid(c, r, true) == false);  // o != 0, o != cap, v >= o: invalid
  f.w.players[0].stored_value = 100000;     // v = 100000 < o = 2 x 100000 (the cap 400000 does not bind): valid
  f.t.transfers.pe.rows[kType].value_factor = 2.0f;
  CHECK(event_valid(c, r, true) == true);
  f.t.transfers.pe.rows[kType].value_factor = 1.0f;
  f.w.players[0].stored_value = kStored;
  f.w.deals.station.contracts[0].offer_value = 0;  // cap 0, o = value = 1000000 = v: v >= o and o != cap: invalid
  CHECK(event_valid(c, r, true) == false);
  f.t.transfers.pe.rows[kType].value_factor = 0.0f;  // o == 0: valid
  CHECK(event_valid(c, r, true) == true);
  f.w.deals.entries_known = false;         // undecidable
  CHECK(!event_valid(c, r, true));
}


// A7 I2b-3: the generator (event_offer_date, build_event_offer). Window events 3 (1 July) and 6 (1 January) added to the fixture.
void generator() {
  Fixture f;
  calendar_add(f.w, 3, make_date(2023, 7, 1));
  calendar_add(f.w, 6, make_date(2023, 1, 1));
  f.rebuild_calendar();
  f.t.transfers.pe.rows[kType].offer_flag = 2;
  PickRecord r = f.record();
  r.clubs[0] = H(1);
  {  // a transfer type: no OnMatured draw, the PlayerContract's end drawn by ContractLength (age 26: [3, 5] years -> Below(3))
    f.trace.clear();
    PickContext c = f.ctx();
    CHECK(event_offer_date(c, r) == kDateInvalid && f.trace.empty());
    const auto o = build_event_offer(c, r);
    CHECK(o && *o);
    if (o && *o) {
      const PassDeal& d = **o;
      CHECK(d.player == 0 && d.buyer == H(1) && d.seller == H(0) && !d.loan && d.transfer && d.plan_kind == 2);
      CHECK(has_date(d.contract_end) && d.wage > 0 && d.fee > 0);
    }
    CHECK(f.trace == std::vector<uint32_t>{3});
  }
  f.t.transfers.pe.rows[kType].fee_arg = true;  // a loan type
  {  // no entry end: one Below(100), the loan end is v12 (30 June 2023) or v23
    f.trace.clear();
    PickContext c = f.ctx();
    const auto d = event_offer_date(c, r);
    CHECK(d && f.trace == std::vector<uint32_t>{100});
    CHECK(d && has_date(*d) && date_before(make_date(2023, 6, 29), *d));
  }
  {  // the entry's contract ends before v12: Date_Invalid (a transfer offer), no draw
    f.w.deals.station.contracts[0].end = make_date(2023, 1, 31);
    f.trace.clear();
    PickContext c = f.ctx();
    CHECK(event_offer_date(c, r) == kDateInvalid && f.trace.empty());
  }
  {  // the entry ends between v12 and v23: v12, no draw
    f.w.deals.station.contracts[0].end = make_date(2023, 9, 30);
    f.trace.clear();
    PickContext c = f.ctx();
    CHECK(event_offer_date(c, r) == make_date(2023, 6, 30) && f.trace.empty());
    const auto o = build_event_offer(c, r);
    CHECK(o && *o && (*o)->loan && (*o)->loan_end == make_date(2023, 6, 30) && !has_date((*o)->contract_end) && f.trace.empty());
  }
  f.t.transfers.pe.rows[kType].fee_arg = false;
  {  // an unsignable player: refused (the record is dropped); the PlayerContract's draw still happens (built before its check)
    f.w.players[0].age = 45;
    f.trace.clear();
    PickContext c = f.ctx();
    const auto o = build_event_offer(c, r);
    CHECK(o && !*o && f.trace.size() == 1);
    f.w.players[0].age = 26;
  }
  {  // the entries unknown: not decidable for a loan type
    f.t.transfers.pe.rows[kType].fee_arg = true;
    f.w.deals.entries_known = false;
    PickContext c = f.ctx();
    CHECK(!build_event_offer(c, r));
  }
}
}  // namespace

int main() {
  passes();
  candidates();
  valuation();
  validity();
  generator();
  if (fails) std::printf("%d failure(s)\n", fails);
  else std::printf("player_event_pick: all checks passed\n");
  return fails ? 1 : 0;
}
