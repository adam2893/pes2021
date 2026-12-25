// A7 path I, stage I2b: the shared agent deal queue and its flush (docs/a7-path-i-criteria-2026-12-12.md 8.1; no game data). Internal
// tests of the port's static reading (session 123, probable); they do not verify the game.
//   I2b-1  two queued offers for user players flush in queue order (I1's post for each), the queue is empty after, and a second flush
//          on the same day changes nothing (the World hash is unchanged: no double post).
//   I2b-4  a World with a non-empty queue round-trips through both save kinds; an empty queue adds no state component.
// The CPU-to-CPU branch of the flush is T7's execution, covered by the daily club pass and layer pass tests through run_agents_day.
#include "ml/calendar.h"
#include <cstdio>
#include <string>
#include <vector>

#include "ml/agent_queue.h"
#include "ml/user_incoming.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kBuyer = (9u << 14) | 1;

// User club (index 0, players 0..19), a CPU club (index 1, players 20..29); window events 3, 5, 6, 8; season July 2023 to June 2024.
static World make_world(uint32_t today) {
  World w;
  for (auto [h, user] : {std::pair{kUser, true}, std::pair{kBuyer, false}}) {
    Team t;
    t.handle = h;
    t.kind = 1;
    t.user = user;
    w.teams.push_back(t);
  }
  w.players.resize(30);
  w.dev.resize(30);
  for (uint32_t i = 0; i < 30; ++i) {
    Player& p = w.players[i];
    const bool user = i < 20;
    p.id30 = 1000 + i;
    p.age = 26;
    p.contract_year = 2027;
    p.contract_month = 8;
    p.team0 = user ? kUser : kBuyer;
    w.teams[user ? 0 : 1].roster.push_back(i);
  }
  w.manager_club = kUser;
  w.deals.entries_known = true;  // no tracker entries, as in a built career: the fee cap (message 0x52) is decidable
  w.season_month = 7;
  w.year = 2023;
  w.date = today;
  w.day = day_of_year(today);
  w.calendar.assign(kCalendarRows, CalendarRow{});
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2024, 1, 1));
  calendar_add(w, 8, make_date(2024, 1, 31));
  return w;
}

static PassDeal offer(uint32_t player, bool loan) {
  PassDeal d;
  d.player = player;
  d.buyer = kBuyer;
  d.seller = kUser;
  d.transfer = true;
  d.loan = loan;
  d.fee = loan ? 57374 : 675400;
  d.loan_end = loan ? make_date(2024, 6, 30) : 0x0000FFFFu;
  d.contract_end = loan ? 0x0000FFFFu : make_date(2027, 6, 30);
  d.wage = loan ? 0 : 42000;
  d.offer_value = loan ? 0 : 510000;
  d.plan_kind = 1;
  return d;
}

int main() {
  const Xorshift128 rng{{0x12345678u, 0x9abcdef0u, 0x0fedcba9u, 0x87654321u}};
  const MlTables t;
  const uint32_t jul4 = make_date(2023, 7, 4);
  {  // I2b-1
    World w = make_world(jul4);
    queue_deal(w, offer(4, false));
    queue_deal(w, offer(7, true));
    CHECK(w.agents.deal_queue.size() == 2);
    DealsReport r;
    Xorshift128 g = rng;
    const FlushReport f = flush_agent_deals(w, t, jul4, &g, &r);
    // A7 I3b: the flush answers the transfer's PlayerContract (due today). Session 141: AnswerAgreesNibble3 agrees a CPU buyer's
    // PlayerContract with no chance and no draw (probe 107), so the missing asking price no longer matters: no issue, no boundary, the
    // generator untouched, the PlayerContract status 3.
    CHECK(f.posted_incoming == 2 && f.executed.empty() && f.issues.empty());
    CHECK(g.s == rng.s && !w.deals.first_unsupported.set());
    CHECK(w.agents.deal_queue.empty());
    // Queue order: the transfer's TeamContract and PlayerContract, then the loan's TeamContract (station order = post order).
    CHECK(w.deals.station.contracts.size() == 3);
    if (w.deals.station.contracts.size() == 3) {
      CHECK(w.deals.station.contracts[0].kind == kContractTeam && w.deals.station.contracts[0].player == 4);
      CHECK(w.deals.station.contracts[1].kind == kContractPlayer && w.deals.station.contracts[1].subject == 4 &&
            w.deals.station.contracts[1].status == 3);
      CHECK(w.deals.station.contracts[2].kind == kContractTeam && w.deals.station.contracts[2].player == 7 &&
            w.deals.station.contracts[2].loan_date == make_date(2024, 6, 30));
    }
    CHECK(w.deals.lists[1].size() == 2);
    const auto before = world_state::snapshot(w, rng);
    DealsReport r2;
    const FlushReport f2 = flush_agent_deals(w, t, jul4, &g, &r2);
    CHECK(f2.posted_incoming == 0 && f2.executed.empty() && r2.station_messages.empty() && r2.manager_messages.empty());
    CHECK(world_state::snapshot(w, rng) == before);
  }
  {  // I2b-4
    World w = make_world(jul4);
    const auto empty_snap = world_state::snapshot(w, rng);
    bool has_component = false;
    for (const auto& [k, v] : empty_snap) has_component = has_component || k == "agent_queue";
    CHECK(!has_component);
    queue_deal(w, offer(4, false));
    queue_deal(w, offer(7, true));
    for (const bool session : {false, true}) {
      const auto bytes = session ? save_session(w, rng, nullptr) : save_career(w);
      const WorldSave s = load_world(bytes);
      CHECK(s.world.agents.deal_queue == w.agents.deal_queue);
      CHECK(world_state::snapshot(s.world, rng) == world_state::snapshot(w, rng));
    }
    CHECK(world_state::snapshot(w, rng) != empty_snap);
  }
  std::printf(fails ? "FAILED\n" : "agent_queue ok\n");
  return fails ? 1 : 0;
}
