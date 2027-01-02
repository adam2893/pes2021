// A7 stage 2b, internal tests (docs/a7-renewals-criteria-2026-12-08.md section 5, "Internal tests"; no game data). They pin the port's reading
// of the rules; they do not verify the game (the game vectors are user_renewal_test).
//   U1 term table at 23/24, 31/32, 34/35 and nibble 3; hit chance; option value rounding.
//   U2 end date with event 5 passed and not passed; next contract window end.
//   U3 candidate window 364 / 365 days and a past end; each skip branch; message 101 only when a count is non-zero.
//   U4 creator: draws and hits replayed from the generator (boundary p == draw hits; kind 3 with position > 3: p = 0 and the draw is taken);
//      a3 = 0 takes no draw; option rank ties at 5 and 40 squad members (MSVC sort replica).
//   U5 lifecycle: rounds, no close from 2 to 30 January, 31 January acceptance (status 4, entry 0, record end and wage), status 5, slot emptied.
//   U6 gates nonzero: no acceptance and the request lapses on 1 February (status 2, message 118).
//   U7 entry state persists until the player leaves.
//   U8 persistence: save and resume on 1 January after the requests, 15 January and 31 January before the acceptance equal the straight run.
#include <array>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>

#include "competition/club_ranking.h"
#include "ml/calendar.h"
#include "ml/user_renewal.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kClub = (5u << 14) | 0;  // team index 0
static const uint32_t kJan1 = make_date(2023, 1, 1);

// A user club of `n` players (indices 0..n-1, roster order). All ratings tie (empty rating tables give every player the same value); ages,
// Finishing and the awareness fields are set by the caller. Contracts end 2023-08-31.
static World make_world(size_t n) {
  World w;
  Team t;
  t.handle = kClub;
  t.kind = 1;
  t.user = true;
  for (uint32_t i = 0; i < n; ++i) t.roster.push_back(i);
  w.teams.push_back(t);
  w.players.resize(n);
  w.dev.resize(n);
  for (size_t i = 0; i < n; ++i) {
    Player& p = w.players[i];
    p.age = 28;
    p.contract_year = 2023;
    p.contract_month = 8;
    p.wage = 1000;
    p.stored_wage = 1000;
    p.team0 = kClub;
    p.morale = 50;
    w.dev[i].f[0] = 5;  // registered position (not a goalkeeper)
    w.squad_meter.insert(uint32_t(i), 50);
  }
  w.club_rank_byte[kClub] = 5;
  w.club_ranking = {kClub};
  calendar_add(w, 5, make_date(2022, 8, 31));
  calendar_add(w, 8, make_date(2023, 1, 31));
  w.season_month = 8;
  w.year = 2023;
  w.date = kJan1;
  w.day = 0;
  w.calendar.assign(365, CalendarRow{});
  calendar_add(w, 6, make_date(2023, 1, 1)); calendar_add(w, 31, make_date(2023, 1, 1));
  calendar_add(w, 8, make_date(2023, 1, 31)); calendar_add(w, 31, make_date(2023, 1, 31));
  calendar_add(w, 5, make_date(2023, 8, 31));
  return w;
}

struct Day {  // the user block of run_day for one date, by hand (the wiring itself is user_renewal_test V4)
  World& w;
  const MlTables& t;
  Xorshift128& rng;
  DealsReport rep;
  std::vector<std::string> issues;
  RenewalStats st;
  void run(uint32_t date) {
    renewal_prune_entries(w);
    if (day_has_event(w, date, kEventRenewals)) renewal_daily_first(w, t, date, rng, &rep, &issues, &st);
    tracker_daily_step(w.deals, date, day_has_event(w, date, kCalendarEventSlotsClosed), &rep);
    renewal_accept_day(w, date, &rep, &issues);
    station_daily_step(w.deals, date, nullptr, nullptr, &rep);
  }
};

static uint32_t add_days(uint32_t d, int n) { return date_from_day_number(day_number(d) + n); }

static const MlTables kTables;

int main() {
  // U1.
  CHECK(renewal_term(23, 0) == 3 && renewal_term(24, 0) == 5 && renewal_term(31, 0) == 5 && renewal_term(32, 0) == 2);
  CHECK(renewal_term(34, 0) == 2 && renewal_term(35, 0) == 1 && renewal_term(40, 0) == 1 && renewal_term(18, 0) == 3);
  CHECK(renewal_term(23, 3) == 2 && renewal_term(31, 3) == 2 && renewal_term(40, 3) == 2 && renewal_term(31, 6) == 5);
  CHECK(renewal_hit_chance(1, 1) == 80 && renewal_hit_chance(8, 9) == 5 && renewal_hit_chance(9, 9) == 0 && renewal_hit_chance(20, 20) == 0);
  // base 10 / 20 / 30 / 30 by kind 0..3, float arithmetic, truncation toward zero; 0 for another kind.
  CHECK(renewal_option_value(0, 5, 123457) == 185);    // 15 / 10000 x 123457 = 185.19
  CHECK(renewal_option_value(1, 10, 100000) == 300);   // UI: base + 10
  CHECK(renewal_option_value(2, 1, 99999) == 309);     // 31 / 10000 x 99999 = 309.99
  CHECK(renewal_option_value(3, 3, 50000) == 165);
  CHECK(renewal_option_value(0, 5, -123457) == -185 && renewal_option_value(0, 0, 0) == 0 && renewal_option_value(7, 3, 100000) == 0);
  CHECK(renewal_option_value(0, 0, 9) == 0);           // 0.009 truncates to 0

  // U2.
  {
    World w = make_world(1);
    w.players[0].age = 31;
    CHECK(renewal_end_date(w, 0, make_date(2023, 1, 1)) == make_date(2028, 8, 31));   // 2022 + 5 + 1: event 5 has passed
    CHECK(renewal_end_date(w, 0, make_date(2022, 8, 1)) == make_date(2027, 8, 31));   // not passed
    CHECK(renewal_end_date(w, 0, make_date(2022, 8, 31)) == make_date(2027, 8, 31));  // guess: the event day itself is not passed
    w.players[0].w13c = 3;
    CHECK(renewal_end_date(w, 0, make_date(2023, 1, 1)) == make_date(2025, 8, 31));   // nibble 3: term 2
    calendar_remove_type(w, 5);
    CHECK(!renewal_end_date(w, 0, make_date(2023, 1, 1)));
    World v = make_world(1);
    CHECK(next_contract_window_end(v, make_date(2023, 1, 1)) == make_date(2023, 1, 31));
    CHECK(next_contract_window_end(v, make_date(2023, 1, 31)) == make_date(2023, 8, 31));  // guess: strictly after
    CHECK(next_contract_window_end(v, make_date(2023, 2, 1)) == make_date(2023, 8, 31));
    CHECK(next_contract_window_end(v, make_date(2023, 9, 1)) == make_date(2024, 1, 31));
    // ComAgent_DailyWorkGate's first-window branch (settings audit S131-1): Enabled always open; Disabled open only after the window
    // end following the season's first day (invalid: today), closed on the end date itself.
    World g = make_world(1);
    g.season_start = make_date(2022, 7, 1);
    g.date = make_date(2022, 7, 15);
    CHECK(first_window_open(g, make_date(2022, 7, 15)) == true);
    g.contract_gate = false;
    CHECK(first_window_open(g, make_date(2022, 7, 15)) == false);
    CHECK(first_window_open(g, make_date(2022, 8, 31)) == false);
    CHECK(first_window_open(g, make_date(2022, 9, 1)) == true);
    CHECK(first_window_open(g, make_date(2023, 1, 10)) == true);
    g.season_start = kDateInvalid;
    g.date = make_date(2023, 1, 5);  // today: the next end is 31 January
    CHECK(first_window_open(g, make_date(2023, 1, 31)) == false && first_window_open(g, make_date(2023, 2, 1)) == true);
    calendar_remove_type(v, 8);
    CHECK(!next_contract_window_end(v, make_date(2023, 1, 1)));
    calendar_remove_type(g, 5);
    calendar_remove_type(g, 8);
    CHECK(!first_window_open(g, make_date(2023, 2, 1)));
  }

  // U3. Candidate window (a small squad opens every request: no score).
  {
    World w = make_world(6);
    Xorshift128 rng;
    rng.s = {1, 2, 3, 4};
    // 2023-12-31 is 364 days after 1 January 2023 (candidate); the same end seen from 31 December 2022 is 365 days (not); a past end is not.
    w.players[0].contract_year = 2023; w.players[0].contract_month = 12;
    w.players[1].contract_year = 2024; w.players[1].contract_month = 1;
    w.players[2].contract_year = 2022; w.players[2].contract_month = 12;
    w.players[3].contract_year = 0; w.players[3].contract_month = 0;  // no contract
    RenewalStats st;
    DealsReport rep;
    std::vector<std::string> issues;
    renewal_daily_first(w, kTables, kJan1, rng, &rep, &issues, &st);
    CHECK(issues.empty());
    CHECK(st.candidates == 3 && st.requests == 3);  // players 0, 4, 5 (player 4 and 5 end 2023-08-31)
    CHECK(st.requested == std::vector<uint32_t>({0, 4, 5}));
    World v = make_world(2);
    v.players[0].contract_year = 2023; v.players[0].contract_month = 12;
    RenewalStats s2;
    renewal_daily_first(v, kTables, make_date(2022, 12, 31), rng, nullptr, &issues, &s2);
    CHECK(s2.candidates == 1 && s2.requests == 1);  // 2023-08-31 (player 1) in 243 days; player 0's 2023-12-31 is 365 days away
    World x = make_world(1);
    x.players[0].contract_year = 2023; x.players[0].contract_month = 1;
    RenewalStats s3;
    renewal_daily_first(x, kTables, make_date(2023, 1, 31), rng, nullptr, &issues, &s3);
    CHECK(s3.candidates == 1);  // guess: an end on today counts (0 days)
  }

  // U3b. Each skip branch, and message 101.
  {
    World w = make_world(5);
    w.deals.entry_state[0] = kEntryRequested;  // state != 0: skipped, not counted
    w.players[1].w13c |= 0x4000000u;           // bit 26: skipped, not counted
    // player 2: an open (status 1) list-2 negotiation: counted as B; player 3: status 3: counted as A; player 4: a plain candidate.
    for (auto [pl, st] : {std::pair<uint32_t, uint8_t>{2, 1}, {3, 3}}) {
      Contract c; c.kind = kContractPlayer; c.subject = pl;
      const uint16_t id = register_contract(w.deals.station, c, st);
      w.deals.lists[2].push_back({{Negotiation{{Round{id, 1, kJan1, kJan1}}}}});
    }
    Xorshift128 rng;
    rng.s = {9, 8, 7, 6};
    DealsReport rep;
    std::vector<std::string> issues;
    RenewalStats st;
    renewal_daily_first(w, kTables, kJan1, rng, &rep, &issues, &st);
    CHECK(st.candidates == 5 && st.requests == 1 && st.requested == std::vector<uint32_t>({4}));
    CHECK(rep.renewal_counts.size() == 1 && rep.renewal_counts[0][0] == 2 && rep.renewal_counts[0][1] == 1);  // {A: status 3 + request, B: status 1}
    CHECK(w.deals.entry_state.at(4) == kEntryRequested && w.deals.entry_state.at(0) == kEntryRequested && !w.deals.entry_state.count(2));
    World none = make_world(3);
    for (Player& p : none.players) p.contract_year = 2030;
    DealsReport r2;
    renewal_daily_first(none, kTables, kJan1, rng, &r2, &issues, nullptr);
    CHECK(r2.renewal_counts.empty() && none.deals.empty());  // no count, no message 101, no state
  }

  // U4. The creator against the generator. One player, so every rank is 1 and p = 80 for kinds 0 and 1, kind 2 for positions 4..12,
  // kind 3 for positions <= 3; 0 otherwise (the draw is still taken).
  {
    World w = make_world(1);
    const Team& club = w.teams[0];
    size_t boundary = 0, kind3_zero_hits = 0, kind3_bounds = 0;
    for (uint32_t seed = 1; seed < 6000; ++seed) {
      for (int pos : {0, 5}) {  // a goalkeeper (kind 3 live) and a position above 3 (kind 3 chance 0)
        w.dev[0].f[0] = pos;
        Xorshift128 rng, ref;
        rng.s = ref.s = {seed, 2 * seed + 1, 3, 4};
        std::vector<uint32_t> trace;
        rng.trace = &trace;
        const auto o = create_renewal(w, kTables.development, club, 0, kJan1, nullptr, rng);
        CHECK(o.has_value());
        size_t hits = 0;
        for (int kind : kRenewalOptionOrder) {
          // kind 2 needs line 1 or 2 (registered position 4..12), kind 3 a position <= 3 (session 101 oracle run, probe 95 p296)
          const int p = (kind == 3 && pos > 3) || (kind == 2 && (pos < 4 || pos > 12)) ? 0 : 80;
          const uint32_t draw = ref.below(100);
          const bool hit = p >= int(draw);
          if (draw == uint32_t(p)) ++boundary;
          if (kind == 3 && pos > 3) { ++kind3_bounds; if (hit) ++kind3_zero_hits; }
          CHECK(o->hit[size_t(kind)] == hit);
          if (hit) { ++hits; const int extra = 1 + int(ref.below(10)); CHECK(o->options[size_t(kind)] == renewal_option_value(kind, extra, o->wage)); }
          else CHECK(o->options[size_t(kind)] == 0);
        }
        CHECK(trace.size() == 4 + hits && rng.s == ref.s);
      }
    }
    std::printf("U4: %zu boundary draws (p == draw), kind 3 with position > 3: %zu draws taken, %zu hits at draw 0\n", boundary, kind3_bounds, kind3_zero_hits);
    CHECK(boundary > 0 && kind3_zero_hits > 0 && kind3_bounds > 0);
    // a3 = 0: no draw; a hit where the entry is set, base + 10.
    Xorshift128 rng;
    rng.s = {5, 6, 7, 8};
    const auto before = rng.s;
    const std::array<bool, 4> ui = {true, false, true, false};
    const auto o = create_renewal(w, kTables.development, club, 0, kJan1, &ui, rng);
    CHECK(o && rng.s == before && o->hit[0] && !o->hit[1] && o->hit[2] && !o->hit[3]);
    CHECK(o->options[0] == renewal_option_value(0, 10, o->wage) && o->options[2] == renewal_option_value(2, 10, o->wage) && o->options[1] == 0);
    World nev = make_world(1);
    calendar_remove_type(nev, 5);
    CHECK(!create_renewal(nev, kTables.development, club, 0, kJan1, nullptr, rng) && rng.s == before);  // fails closed without a draw
  }

  // U4b. Ties: 5 and 40 players with repeated ages (20 to 23, in a fixed pattern), all other values equal. The expected ranks are the MSVC sort
  // replica's own (<= 32 members: insertion sort, stable; above: introsort), applied to the lists the game builds in roster order: age
  // ascending (kind 0), age descending (kind 1), the rest equal (kind 2, the rating list; kind 3 has p = 0 for position 5). This pins the
  // list order, the comparator directions and the tie handling, not the sort itself.
  for (size_t n : {size_t(5), size_t(40)}) {
    World w = make_world(n);
    struct E { uint32_t i; int v; };
    auto ranks = [&](auto less, auto value) {
      std::vector<E> order;
      for (uint32_t i = 0; i < n; ++i) order.push_back({i, value(i)});
      pes::competition::msvc_sort(order, less);
      std::vector<int> rank(n);
      for (size_t k = 0; k < n; ++k) rank[order[k].i] = int(k) + 1;
      return rank;
    };
    for (size_t i = 0; i < n; ++i) { w.players[i].age = 20 + int((i * 7) % 4); w.dev[i].f[0x2D] = w.players[i].age; }
    const auto asc = ranks([](const E& a, const E& b) { return a.v < b.v; }, [&](uint32_t i) { return w.players[i].age; });
    const auto desc = ranks([](const E& a, const E& b) { return a.v > b.v; }, [&](uint32_t i) { return w.players[i].age; });
    const auto flat = ranks([](const E& a, const E& b) { return a.v > b.v; }, [](uint32_t) { return 7; });  // the rating list: all equal
    bool differs = false;
    for (size_t k = 0; k < n; ++k) differs = differs || asc[k] != desc[k];
    std::printf("U4b: %zu players, asc / desc rank lists differ: %s\n", n, differs ? "yes" : "no");
    for (uint32_t k = 0; k < n; ++k) {
      for (uint32_t seed = 1; seed < 300; ++seed) {
        Xorshift128 rng, ref;
        rng.s = ref.s = {seed, 11, 12, 13};
        const auto o = create_renewal(w, kTables.development, w.teams[0], k, kJan1, nullptr, rng);
        for (int kind : kRenewalOptionOrder) {
          const int ra = kind == 0 ? asc[k] : kind == 1 ? desc[k] : flat[k];  // kind 2: all Finishing equal, ties in roster order = flat
          const int pk = kind == 3 ? 0 : renewal_hit_chance(ra, flat[k]);
          const bool hit = pk >= int(ref.below(100));
          CHECK(o->hit[size_t(kind)] == hit);
          if (hit) ref.below(10);
        }
        CHECK(rng.s == ref.s);
      }
    }
  }

  // U5. Lifecycle with two requests (players 0 and 1 end 2023-08-31; players 2.. end 2030).
  Xorshift128 base;
  base.s = {21, 22, 23, 24};
  auto lifecycle_world = [] {
    World w = make_world(4);
    w.players[0].age = 31;
    w.players[1].age = 24;
    w.players[2].contract_year = w.players[3].contract_year = 2030;
    return w;
  };
  {
    World w = lifecycle_world();
    w.manager_club = kClub;  // the renewal answer's finance step needs the manager's club (session 105)
    Xorshift128 rng = base;
    Day day{w, kTables, rng, {}, {}, {}};
    day.run(kJan1);
    CHECK(day.issues.empty() && day.st.requests == 2 && w.deals.lists[2].size() == 2);
    Xorshift128 draw_check = base;
    std::vector<uint32_t> tr;
    draw_check.trace = &tr;
    for (uint32_t k : {0u, 1u}) create_renewal(w, kTables.development, w.teams[0], k, kJan1, nullptr, draw_check);
    CHECK(rng.s == draw_check.s);  // the request, answer and commit take no draw beyond the creator's
    for (size_t k = 0; k < 2; ++k) {
      const Negotiation& n = w.deals.lists[2][k].negotiations[0];
      CHECK(n.rounds.size() == 2 && n.rounds[0].contract == n.rounds[1].contract);
      CHECK(n.rounds[0].kind == 1 && n.rounds[0].date_a == kJan1 && n.rounds[0].date_b == kJan1);
      CHECK(n.rounds[1].kind == 2 && n.rounds[1].date_a == kJan1 && n.rounds[1].date_b == make_date(2023, 1, 31));
      const Contract* c = find_contract(w.deals.station, n.rounds[0].contract);
      CHECK(c && c->status == 3 && c->kind == kContractPlayer && c->subject == k);
      CHECK(c && c->options == (std::array<int32_t, 4>{}));  // the submit's prune removes every creator option (probe 102)
      CHECK(c && c->end == (k == 0 ? make_date(2028, 8, 31) : make_date(2028, 8, 31)));  // age 31 -> 5 years, age 24 -> 5 years, + 1
    }
    CHECK(w.deals.entry_state.at(0) == kEntryRequested && w.deals.entry_state.at(1) == kEntryRequested);
    CHECK(day.rep.renewal_counts.size() == 1 && day.rep.handle_set_adds.size() == 2);
    const int32_t wage0 = w.deals.station.contracts[0].wage;
    const int32_t wage1 = w.deals.station.contracts[1].wage;
    CHECK(w.deals.station.contracts[0].buyer == kClub && w.finance.wage_commit == 0);
    for (uint32_t d = 2; d <= 30; ++d) {
      Day s{w, kTables, rng, {}, {}, {}};
      s.run(make_date(2023, 1, d));
      CHECK(s.rep.manager_messages.empty() && s.rep.station_messages.empty() && w.deals.lists[2].size() == 2);
    }
    for (const Contract& c : w.deals.station.contracts) CHECK(c.status == 3);
    CHECK(w.players[0].contract_year == 2023 && w.players[0].wage == 1000);
    Day acc{w, kTables, rng, {}, {}, {}};
    acc.run(make_date(2023, 1, 31));
    CHECK(acc.rep.renewals_accepted.size() == 2 && acc.issues.empty());
    CHECK(w.deals.entry_state.empty());
    CHECK(w.players[0].contract_year == 2028 && w.players[0].contract_month == 8 && w.players[0].wage == wage0);
    CHECK(w.players[1].contract_year == 2028 && w.players[1].contract_month == 8);
    // UserFinance_CommitAnswer kind 0 for players already at the club: the wage commitment moves by old - new for each acceptance
    // (session 105 correction of the stage 2b port; static reading, probable). No pending signing, no budget change.
    CHECK(w.finance.wage_commit == (1000 - wage0) + (1000 - wage1) && w.finance.pending.empty() && w.finance.transfer == 0);
    for (const Contract& c : w.deals.station.contracts) CHECK(c.status == 5);  // 4 on the day, 5 by the station step the same day
    CHECK(acc.rep.apply_requests.size() == 2 && w.deals.lists[2].size() == 2);
    Day after{w, kTables, rng, {}, {}, {}};
    after.run(make_date(2023, 2, 1));
    CHECK(w.deals.lists[2].empty() && after.rep.manager_messages.empty() && after.rep.station_messages.empty());  // R: emptied, no message
    // no second request next season for these players: their new contracts end in 2028
    Day next{w, kTables, rng, {}, {}, {}};
    next.run(make_date(2024, 1, 1));
    CHECK(next.st.requests == 0);
  }

  // U6. Gate fields nonzero: no acceptance; the request lapses on 1 February.
  for (int which : {0, 1}) {
    World w = lifecycle_world();
    if (which == 0) w.deadline_hours = 1; else w.deadline_started = 1;
    Xorshift128 rng = base;
    Day first{w, kTables, rng, {}, {}, {}};
    first.run(kJan1);
    for (uint32_t d = 2; d <= 31; ++d) { Day s{w, kTables, rng, {}, {}, {}}; s.run(make_date(2023, 1, d)); CHECK(s.rep.renewals_accepted.empty()); }
    CHECK(w.deals.lists[2].size() == 2 && w.players[0].contract_year == 2023);
    Day lapse{w, kTables, rng, {}, {}, {}};
    lapse.run(make_date(2023, 2, 1));
    CHECK(w.deals.lists[2].empty());
    CHECK(lapse.rep.manager_messages.size() >= 2 && lapse.rep.manager_messages[0].first == kManagerMsgSlotClosed && lapse.rep.manager_messages[0].second == 2);
    for (const Contract& c : w.deals.station.contracts) CHECK(c.status == 2);
    CHECK(w.players[0].contract_year == 2023);
    // U7. The entry state stays 1: a candidate again next 1 January is skipped; after the player leaves the entry goes and he is asked.
    w.players[0].contract_year = 2024; w.players[0].contract_month = 6;
    // The 1 January 2024 slots the year-turn refill adds (the calendar is dated: the 2023 slots do not answer for 2024).
    calendar_add(w, 6, make_date(2024, 1, 1)); calendar_add(w, 31, make_date(2024, 1, 1));
    Day nextyear{w, kTables, rng, {}, {}, {}};
    nextyear.run(make_date(2024, 1, 1));
    CHECK(nextyear.st.requests == 0 && w.deals.entry_state.count(0) && w.deals.entry_state.at(0) == kEntryRequested);
    w.teams[0].roster.erase(w.teams[0].roster.begin());  // player 0 leaves
    renewal_prune_entries(w);
    CHECK(!w.deals.entry_state.count(0));
    w.teams[0].roster.insert(w.teams[0].roster.begin(), 0);  // and returns
    Day again{w, kTables, rng, {}, {}, {}};
    again.run(make_date(2024, 1, 1));
    CHECK(again.st.requests == 1 && again.st.requested == std::vector<uint32_t>({0}));
  }

  // U8. Persistence: resume from a save at three points, equal to the straight run (state hash and generator).
  {
    const uint32_t end = make_date(2023, 2, 3);
    auto run = [&](World& w, Xorshift128& rng, uint32_t from, uint32_t to) {
      for (uint32_t d = from; day_number(d) <= day_number(to); d = add_days(d, 1)) { Day s{w, kTables, rng, {}, {}, {}}; s.run(d); }
    };
    World straight = lifecycle_world();
    Xorshift128 rs = base;
    run(straight, rs, kJan1, end);
    const auto want = world_state::snapshot(straight, rs);
    CHECK(straight.players[0].contract_year == 2028);
    // cut: the last day run before the save; 31 January is cut at the 30th, so the acceptance happens after the resume.
    for (uint32_t cut : {make_date(2023, 1, 1), make_date(2023, 1, 15), make_date(2023, 1, 30)}) {
      World w = lifecycle_world();
      Xorshift128 rng = base;
      run(w, rng, kJan1, cut);
      CHECK(!w.deals.entry_state.empty() && w.players[0].contract_year == 2023);
      for (bool career : {false, true}) {
        const auto bytes = career ? save_career(w) : save_session(w, rng, nullptr);
        WorldSave ld = load_world(bytes);
        CHECK(world_state::snapshot(ld.world, rng) == world_state::snapshot(w, rng));
        World r = ld.world;
        Xorshift128 rr = rng;
        run(r, rr, add_days(cut, 1), end);
        CHECK(world_state::snapshot(r, rr) == want);
      }
    }
    // an older save version is refused
    std::vector<uint8_t> old = save_career(straight);
    old[8] = uint8_t(kOldestWorldSave - 1);
    bool refused = false;
    try { load_world(old); } catch (const std::runtime_error&) { refused = true; }
    // the ML General Settings the simulation reads survive a career save with non-default values (settings audit, session 131)
    {
      World z = lifecycle_world();
      z.transfer_stops = 5; z.agents.difficulty = 4; z.renewal_setting = 0; z.contract_gate = false; z.finance.level = 4;
      const World lz = load_world(save_career(z)).world;
      CHECK(lz.transfer_stops == 5 && lz.agents.difficulty == 4 && lz.renewal_setting == 0 && !lz.contract_gate && lz.finance.level == 4);
      Xorshift128 zr = base;
      CHECK(world_state::snapshot(lz, zr) == world_state::snapshot(z, zr));
      World y = z;
      y.transfer_stops = 31;
      CHECK(world_state::snapshot(y, zr) != world_state::snapshot(z, zr));  // the setting is in the state hash
    }
    CHECK(refused && kWorldSaveVersion == 53);  // v53: the mode (UI-11); v51: the second answer of a scene (UI-9b); v48: the stored plans, the support settings and who joins the attack (UI-5); v47: what the staff has explained (UI-4); v46: who came from the youth team (UI-4); v45: the shirt numbers (UI-4); v44: the seasons, titles and diaries of the manager (UI-4); v43: the income of the followers and of the shop, the last month and what is new in the money (UI-4); v42: what severance has cost (UI-4); v41: the mailbox (UI-3); v40: the whole tactics of a team and a coach, with the set-piece takers (S1E-4); v39: TrainingEntry::top_ratings (MD1); v37: the coaches and the offers to the manager (S1e B, C); v36: match goals and assists, World::awards (S1d D); v35: World::treble_noted (S1d); v34: World::last_results (S1c E); v33: the club ranking's strengths (S1c RANK-1); v32: the agents' search layers in the career save (T7 W3); v31: RegWords::next (T7-A8-1); v30: World::transfer_stops (settings audit S131-2); v29: the agent's list 4 (A7 I3); v28: the dated calendar; v27: the agent deal queue (A7 I2b); v26: PendingEvent clubs / value (A7 I2a); v25: the tracker's held-contract references (A7 I2a-0, session 122)
  }

  std::printf(fails ? "user_renewal_unit_test: FAILED (%d)\n" : "user_renewal_unit_test: ok\n", fails);
  return fails ? 1 : 0;
}
