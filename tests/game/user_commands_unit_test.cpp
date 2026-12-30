// A7 path E, internal tests (docs/a7-path-e-criteria-2026-12-09.md section 4: E2 to E5; no game data). They pin the port's static reading
// (sessions 104/105, probable); they do not verify the game (E6, a VM capture, does).
//   E2  success on a window-end day (D = today): statuses, finance (pending, commitment, budget, last fee, ledger), the move, the squad
//       meter, the competing negotiation closed, the reported messages; every other state component unchanged. E2g: the joiner's
//       MLUser_Player_InitTraining draws 23 Below for an outfield player (probe 99c, Bernat); the acceptance itself draws nothing.
//   E3  (a) an ordinary window day: D = tomorrow, queued, executed by run_due_user_deals on D and not before; window closed: D = the next
//       window start. (b) fee above the budget: executed, budget negative. (d) pending table full: no reservation, the rest unchanged.
//       (e) user squad of 40: removed from the seller, not appended, slot 0 points at the user club. (f) unsupported deals and command
//       ids: no change at all.
//   E4  (a) unknown ids or slot: no change. (b) the user's own proposal: that answer is skipped (no finance), PostDeal_B still runs.
//       (c) the same command again on the same day: the static reading charges and moves again (no guard read; recorded, unverified).
//   E6  the probe 99 vector (Bernat, 4 / 7 July 2022 saves): budget, ledger, pending and rosters before and after.
//   E5  save and load before the command, after it (deal queued), and after the execution: the resumed run equals the straight run.
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "ml/calendar.h"
#include "ml/messages.h"
#include "ml/user_commands.h"
#include "ml/user_offer.h"
#include "ml/user_precheck.h"
#include "ml/user_renewal.h"
#include "ml/world_save.h"
#include "ml/world_state.h"

using namespace pes::ml;
using pes::competition::Xorshift128;

static int fails = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); ++fails; } } while (0)

static const uint32_t kUser = (5u << 14) | 0, kSeller = (9u << 14) | 1, kOther = (11u << 14) | 2;
static const uint32_t kTarget = 25;      // the seller's player the user buys
static const int32_t kFee = 338470, kWage = 5000;
static const uint32_t kEnd = make_date(2026, 6, 30);

// User club (index 0, players 0..19), seller (index 1, players 20..29), a third club (index 2, no players). Window events 3 (1 July),
// 5 (31 August), 6 (1 January), 8 (31 January); season month 8.
static World make_world(uint32_t today, size_t user_squad = 20) {
  World w;
  for (auto [h, user] : {std::pair{kUser, true}, std::pair{kSeller, false}, std::pair{kOther, false}}) {
    Team t;
    t.handle = h;
    t.kind = 1;
    t.user = user;
    w.teams.push_back(t);
  }
  const size_t n = 20 + 10 + (user_squad > 20 ? user_squad - 20 : 0);
  w.players.resize(n);
  w.dev.resize(n);
  for (uint32_t i = 0; i < n; ++i) {
    Player& p = w.players[i];
    const bool user = i < 20 || i >= 30;
    p.id30 = 1000 + i;
    p.age = 26;
    p.wage = 1000;
    p.contract_year = 2024;
    p.contract_month = 6;
    p.team0 = user ? kUser : kSeller;
    w.teams[user ? 0 : 1].roster.push_back(i);
    w.dev[i].f[0] = 5;
    if (user) w.squad_meter.insert(i, 50);
  }
  w.manager_club = kUser;
  w.finance.loaded = true;
  w.finance.transfer = 1000000;
  w.finance.wage = 100000;
  w.season_month = 8;
  w.year = 2023;
  w.date = today;
  w.day = day_of_year(today);
  w.calendar.assign(365, CalendarRow{});
  calendar_add(w, 3, make_date(2023, 7, 1));
  calendar_add(w, 5, make_date(2023, 8, 31));
  calendar_add(w, 6, make_date(2023, 1, 1));
  calendar_add(w, 8, make_date(2023, 1, 31));
  calendar_add(w, 3, make_date(2022, 7, 1));
  calendar_add(w, 5, make_date(2022, 8, 31));
  calendar_add(w, 6, make_date(2023, 1, 1));
  calendar_add(w, 8, make_date(2023, 1, 31));
  return w;
}

struct Deal { uint16_t pc, tc, rival; };
// The agreed purchase in list 0 slot 0 (two negotiations, last round kind 2, status 1) and a rival club's negotiation on the same player
// in list 0 slot 1.
static Deal add_deal(World& w, int32_t fee = kFee, uint32_t loan_date = kDateInvalid, std::vector<uint64_t> exchange = {}) {
  Contract pc;
  pc.kind = kContractPlayer; pc.subject = kTarget; pc.buyer = kUser; pc.wage = kWage; pc.end = kEnd;
  Contract tc;
  tc.kind = kContractTeam; tc.subject = kSeller; tc.player = kTarget; tc.buyer = kUser; tc.fee = fee; tc.loan_date = loan_date;
  tc.members = std::move(exchange);
  Contract rv;
  rv.kind = kContractPlayer; rv.subject = kTarget; rv.buyer = kOther; rv.wage = 4000; rv.end = kEnd;
  Deal d;
  d.pc = register_contract(w.deals.station, pc, 1);
  d.tc = register_contract(w.deals.station, tc, 1);
  d.rival = register_contract(w.deals.station, rv, 1);
  Negotiation a, b, c;
  a.rounds = {{d.pc, 1, kDateInvalid, kDateInvalid}, {d.pc, 2, kDateInvalid, kDateInvalid}};
  b.rounds = {{d.tc, 2, kDateInvalid, kDateInvalid}};
  c.rounds = {{d.rival, 2, kDateInvalid, kDateInvalid}};
  w.deals.lists[0].push_back({{a, b}});
  w.deals.lists[0].push_back({{c}});
  return d;
}
static UserCommand accept(const Deal& d) { return {{}, kCmdAcceptPurchase, d.pc, d.tc, 0}; }
static uint8_t status_of(const World& w, uint16_t id) { const Contract* c = find_contract(w.deals.station, id); return c ? c->status : 0xFF; }
static bool in_roster(const World& w, size_t team, uint32_t p) {
  for (uint32_t x : w.teams[team].roster) if (x == p) return true;
  return false;
}
static std::vector<std::pair<std::string, std::string>> snap(const World& w) { Xorshift128 r; return world_state::snapshot(w, r); }
static std::string comp(const World& w, const std::string& name) {
  for (const auto& [n, h] : snap(w)) if (n == name) return h;
  return "";
}

// Talks of the manager's club about the seller's player as their answers left them: a transfer (both contracts) or a loan (the club's alone).
static UserCommand add_talks(World& w, bool loan, std::vector<uint64_t> exchange = {}) {
  Contract tc;
  tc.kind = kContractTeam; tc.subject = kSeller; tc.player = kTarget; tc.buyer = kUser; tc.fee = tc.fee_first = kFee; tc.members = std::move(exchange);
  if (loan) tc.loan_date = make_date(2023, 6, 30);
  TrackerSlot s;
  const uint16_t club = register_contract(w.deals.station, tc, 3);
  UserCommand c{{}, kCmdAcceptPurchase, club, kNoContract, uint32_t(w.deals.lists[0].size())};
  if (!loan) {
    Contract pc;
    pc.kind = kContractPlayer; pc.subject = kTarget; pc.buyer = kUser; pc.wage = kWage; pc.end = kEnd;
    c.contract_a = register_contract(w.deals.station, pc, 3);
    c.contract_b = club;
    s.negotiations.push_back({{{c.contract_a, 1, kDateInvalid, kDateInvalid}, {c.contract_a, 2, kDateInvalid, kDateInvalid}}});
  }
  s.negotiations.push_back({{{club, 1, kDateInvalid, kDateInvalid}, {club, 2, kDateInvalid, kDateInvalid}}});
  w.deals.lists[0].push_back(std::move(s));
  return c;
}
// Another club's bid for the manager's player.
static UserCommand add_bid(World& w, uint32_t player, uint32_t buyer) {
  Contract tc;
  tc.kind = kContractTeam; tc.subject = kUser; tc.player = player; tc.buyer = buyer; tc.fee = tc.fee_first = kFee;
  const uint16_t id = register_contract(w.deals.station, tc, 1);
  w.deals.lists[1].push_back({{{{{id, 1, kDateInvalid, kDateInvalid}}}}});
  return {{}, kCmdAcceptOffer, id, kNoContract, uint32_t(w.deals.lists[1].size() - 1)};
}
static UserCommand offer(int id, uint32_t player) {
  UserCommand c;
  c.id = id; c.player = player; c.player_id = 1000 + player; c.buyer = kUser; c.seller = kSeller;
  return c;
}
static long entries_of(const World& w, uint32_t p) { return std::count(w.teams[0].roster.begin(), w.teams[0].roster.end(), p); }

// Play test of 27 December 2026: one player signed twice through two talks. The original's menus keep a second offer away (not_offered); talks that stand side
// by side in an older save must still settle once: one place in the squad, one fee, one newcomer's message.
static void one_player_once(const MlTables& t) {
  using K = ValidatedCommand::Kind;
  using P = PrecheckResult::Kind;
  Xorshift128 rng{{1, 2, 3, 4}};
  const auto refused = [&](World& w, const UserCommand& c) {
    const auto before = save_career(w);
    const auto draws = rng.s;
    const ValidatedCommand v = run_validated_command(w, t, c, nullptr, &rng);
    return v.kind == K::Rejected && v.precheck.kind == P::NotOffered && !v.precheck.reason.empty() && save_career(w) == before && rng.s == draws;
  };
  const auto world = [](uint32_t day) {  // two players more at the seller, who must keep eleven
    World w = make_world(day, 22);
    for (const uint32_t p : {30u, 31u}) {
      w.teams[0].roster.pop_back();
      w.teams[1].roster.push_back(p);
      w.players[p].team0 = kSeller;
    }
    return w;
  };
  const uint32_t deadline = make_date(2023, 1, 31), closed = make_date(2023, 3, 10);  // an agreement of today runs today, or waits for 1 July
  for (const bool loan : {false, true}) {
    World w = world(deadline);
    add_talks(w, loan);
    for (const int id : {kCmdOfferTransfer, kCmdOfferTransferB, kCmdOfferLoan, kCmdOfferShortLoan}) CHECK(refused(w, offer(id, kTarget)));
  }
  for (const bool first : {false, true})
    for (const bool second : {false, true})
      for (const uint32_t day : {deadline, closed}) {
        World w = world(day);
        w.messages.assign(20, new_message(0xFF));
        w.scene_active = true;
        const UserCommand a = add_talks(w, first), b = add_talks(w, second);
        if (!first && second) {  // the settlement would take the loan talks for a stay with us: a fee and no player
          CHECK(refused(w, a));
          CHECK(end_negotiations(w, 0, b.slot).result == CommandResult::Done && refused(w, a));
          station_daily_step(w.deals, date_from_day_number(day_number(w.date) + 1), nullptr, nullptr, nullptr);
        }
        const ValidatedCommand v = run_validated_command(w, t, a, nullptr, &rng);
        CHECK(v.kind == K::Validated && v.report.result == CommandResult::Done && v.report.executed == (day == deadline));
        CHECK((refused(w, b) || w.deals.lists[0][b.slot].negotiations.empty()) && refused(w, a));
        if (day == closed) {
          w.date = make_date(2023, 7, 1);
          run_due_user_deals(w, t, w.date, nullptr, nullptr, &rng);
          CHECK((refused(w, b) || w.deals.lists[0][b.slot].negotiations.empty()) && refused(w, a));
        }
        CHECK(entries_of(w, kTarget) == 1 && !in_roster(w, 1, kTarget));
        CHECK(w.finance.transfer == 1000000 - kFee && w.finance.ledger.size() == 1);
        CHECK(std::count_if(w.messages.begin(), w.messages.end(), [](const auto& m) { return m.id == msg::kNewSigning; }) == 1);
      }
  {  // Talks that ended leave a message until the next stop: no new offer before it goes.
    World w = world(deadline);
    w.messages.assign(20, new_message(0xFF));
    add_talks(w, false);
    CHECK(end_negotiations(w, 0, 0).result == CommandResult::Done);
    CHECK(refused(w, offer(kCmdOfferTransfer, kTarget)));
    messages_keep_only(w, kStopPurgeKeep);
    CHECK(!not_offered(w, kCmdOfferTransfer, kTarget, {}));
  }
  {  // The other conditions of the player's menu, each alone.
    const World base = world(deadline);
    const auto kept = [&](auto&& change) { World w = base; change(w); return not_offered(w, kCmdOfferTransfer, kTarget, {}).has_value(); };
    CHECK(!kept([](World&) {}));
    CHECK(kept([](World& w) { w.players[kTarget].w13c |= 0x10; }) && kept([](World& w) { w.players[kTarget].w13c |= 0x20; }));
    {  // but the one just borrowed can be bought: another menu of the original, without that rule
      World w = world(deadline);
      w.teams[1].roster.erase(std::find(w.teams[1].roster.begin(), w.teams[1].roster.end(), kTarget));
      w.teams[0].roster.push_back(kTarget);
      w.players[kTarget].w13c |= 0x30;
      CHECK(not_offered(w, kCmdOfferTransfer, kTarget, {}));
      w.players[kTarget].f14a |= 1;
      CHECK(!not_offered(w, kCmdOfferTransfer, kTarget, {}));
    }
    CHECK(kept([](World& w) { w.players[kTarget].age = 45; }) && !kept([](World& w) { w.players[kTarget].age = 44; }));
  }
  {  // An exchange player: no offer for him while he is in one, no agreement once he is gone.
    World w = world(deadline);
    const UserCommand a = add_talks(w, false, {7});
    CHECK(tracker_holds_player(w, 7, 0));
    World gone = w;
    gone.teams[0].roster.erase(std::find(gone.teams[0].roster.begin(), gone.teams[0].roster.end(), 7u));
    CHECK(refused(gone, a));
  }
  {  // One of the manager's players and two bids for him.
    World w = world(closed);
    add_bid(w, 3, kSeller);
    const UserCommand b = add_bid(w, 3, kOther);
    CHECK(!not_offered(w, kCmdAcceptOffer, 3, w.deals.lists[1][1]) && !not_offered(w, kCmdReOffer, 3, w.deals.lists[1][1]));
    for (Contract& c : w.deals.station.contracts) if (c.buyer == kSeller) c.status = 4;
    CHECK(refused(w, b) && not_offered(w, kCmdReOffer, 3, w.deals.lists[1][1]));
    for (Contract& c : w.deals.station.contracts) c.status = 1;
    w.teams[0].roster.erase(std::find(w.teams[0].roster.begin(), w.teams[0].roster.end(), 3u));
    CHECK(refused(w, b));
  }
  {  // A renewal in force stays as it is beside talks about the same player (session 128): nothing here closes other talks.
    World w = world(deadline);
    const UserCommand a = add_talks(w, true);
    add_talks(w, false);
    const size_t before = w.deals.station.contracts.size();
    CHECK(run_validated_command(w, t, a, nullptr, &rng).kind == K::Validated);
    CHECK(w.deals.station.contracts.size() == before && w.deals.lists[0].size() == 2 && !w.deals.lists[0][1].negotiations.empty());
  }
}

int main() {
  const MlTables t;
  one_player_once(t);
  {  // E2: success on 31 January (event 8: D = today), window open
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    const World before = w;
    DealsReport r;
    const CommandReport rep = run_user_command(w, t, accept(d), &r);
    CHECK(rep.result == CommandResult::Done && rep.executed && rep.activation == w.date);
    // The rival negotiation in slot 1 is untouched: PostDeal_B closes only negotiations of the accepted slot (0x140EF73D0, session 128).
    CHECK(status_of(w, d.pc) == 4 && status_of(w, d.tc) == 4 && status_of(w, d.rival) == 1);
    CHECK(find_contract(w.deals.station, d.pc)->status_date == w.date);
    // finance: PlayerContract -> pending {ref, wage}, commitment by the headroom change; TeamContract -> last fee, budget, ledger
    // (the reservation is made at the answer and freed by the move, which ran on the same day: E6, probe 99 saves)
    CHECK(w.finance.pending.size() == 1 && (w.finance.pending[0].ref >> 32) == 0 && w.finance.wage_commit == -kWage);
    CHECK(w.finance.last_fee == -kFee && w.finance.transfer == 1000000 - kFee);
    CHECK(w.finance.ledger.size() == 1 && w.finance.ledger[0].amount == -kFee && w.finance.ledger[0].kind == 1);
    // the move
    const Player& p = w.players[kTarget];
    CHECK(in_roster(w, 0, kTarget) && !in_roster(w, 1, kTarget));
    CHECK(p.team0 == kUser && p.loan_owner == kSeller && p.wage == kWage && p.contract_year == 2026 && p.contract_month == 6);
    CHECK((p.w13c & 0xF) == 0 && (p.w13c & 0x30) == 0x30 && w.dev[kTarget].state == 0);
    CHECK(w.squad_meter.find(kTarget));
    // messages: no slot closed (the rival is in another slot), deal list 0x10C0007, the user move, manager messages 65 and 28
    bool closed = false, list0 = false, moved = false, m28 = false;
    for (auto [m, a] : r.station_messages) {
      closed = closed || (m == kMsgSlotClosed && a == d.rival);
      list0 = list0 || m == 0x10C0007;
      moved = moved || (m == 0x10C0015 && a == kTarget);
    }
    for (auto [m, a] : r.manager_messages) m28 = m28 || (m == 28 && a == int(kTarget));
    CHECK(!closed && list0 && moved && m28);
    // no other state changed: every component outside the deal's is equal
    const auto sb = snap(before), sa = snap(w);
    for (const auto& [n, h] : sa) {
      // The deal's components: the record writes (player_*), the squads and their lineup rebuild (team_squad, team_captain), the squad
      // meter (in "misc"), finance, the station and the new path-E components.
      if (n == "all" || n.rfind("player", 0) == 0 || n == "teams" || n == "team_squad" || n == "team_captain" || n == "misc" || n == "finance" ||
          n == "dev" || n == "user_station" || n == "user_deal_terms" || n == "user_ledger")
        continue;
      bool same = false;
      for (const auto& [n2, h2] : sb) same = same || (n2 == n && h2 == h);
      if (!same) std::printf("  changed component: %s\n", n.c_str());
      CHECK(same);
    }
    // the station's activation on D: status 4 -> 5 (the apply step stays reported)
    station_daily_step(w.deals, w.date, nullptr, nullptr, &r);
    CHECK(status_of(w, d.pc) == 5 && status_of(w, d.tc) == 5);
  }
  {  // E2g: generator use (probe 99c): no draw at a deferred acceptance; 23 at the execution (InitTraining for the outfield joiner)
    // The fixture's tables hold no ability list (25 zero ids); give it 20 outfield ids and the five goalkeeper ids (0x10, 0x1C-0x1F).
    MlTables tg = t;
    {
      size_t k = 0;
      for (int id = 0x0E; id <= 0x26 && k < 20; ++id)
        if (id != 0x10 && !(id >= 0x1C && id <= 0x1F)) tg.development.season_dev.ids[k++] = id;
    }
    tg.development.season_dev.ids[20] = 0x10;
    for (int k = 0; k < 4; ++k) tg.development.season_dev.ids[size_t(21 + k)] = 0x1C + k;
    World w = make_world(make_date(2023, 1, 15));
    const Deal d = add_deal(w);
    Xorshift128 rng;
    rng.s = {0x9AB6DDB9u, 0x161DD43Bu, 0x4C6CC0B6u, 0x9ABAF6F9u};  // probe 99b's state at the Mode0 entry (any non-zero state)
    const Xorshift128 start = rng;
    run_user_command(w, tg, accept(d), nullptr, &rng);
    CHECK(rng.s == start.s);
    std::vector<std::string> issues;
    run_due_user_deals(w, tg, make_date(2023, 1, 16), nullptr, &issues, &rng);
    Xorshift128 probe = start;
    int steps = 0;
    while (probe.s != rng.s && steps < 1000) { probe.next(); ++steps; }
    CHECK(steps == 23);
    for (const auto& i : issues) CHECK(i.find("no generator") == std::string::npos);
  }
  {  // E3 (a): an ordinary window day, D = tomorrow; queued; executed on D, not before
    World w = make_world(make_date(2023, 1, 15));
    const Deal d = add_deal(w);
    const CommandReport rep = run_user_command(w, t, accept(d), nullptr);
    CHECK(rep.result == CommandResult::Done && !rep.executed && rep.activation == make_date(2023, 1, 16));
    CHECK(w.deals.queued.size() == 1 && in_roster(w, 1, kTarget));
    CHECK(w.finance.transfer == 1000000 - kFee);  // the money moves at the answer, the player at the execution
    run_due_user_deals(w, t, make_date(2023, 1, 15), nullptr, nullptr);
    CHECK(w.deals.queued.size() == 1 && in_roster(w, 1, kTarget));
    run_due_user_deals(w, t, make_date(2023, 1, 16), nullptr, nullptr);
    CHECK(w.deals.queued.empty() && in_roster(w, 0, kTarget) && !in_roster(w, 1, kTarget));
  }
  {  // E6 vector (probe 99 saves, 2022-12-10 session 106; VM row 24): Juan Bernat, PSG -> the user club, fee 131,141, accepted on 4 July
     // 2022 (an ordinary window day), the player in the squad on 7 July. What the two saves show (data.dat finance block, ledger, pending,
     // team table): transfer budget 641,885 -> 510,744, snapshot unchanged, one ledger entry before {kind 5, amount 0} and the new entry
     // in slot 1 {the player, -131,141, kind 1}, pending empty before and after, user squad 30 -> 31 with the player appended last, the
     // seller 32 -> 31. Not in the saves: the acceptance-time state, the execution date (5, 6 or 7 July), the wage and the RNG.
     // Last fee and wage commitment are 0 on 7 July in the game (the coach consumer 0x140B92910 resets them; its trigger is not read):
     // not compared. The fixture's calendar holds the January window only, so the ordinary window day is 15 January (D = 16 January)
     // in place of 4 July: the vector checks the money, ledger, pending and rosters, not the calendar.
    constexpr int32_t kE6Fee = 131141, kE6Budget = 641885;
    World w = make_world(make_date(2023, 1, 15), 30);
    for (uint32_t i = 0; i < 22; ++i) {  // the seller's squad of 32
      Player p = w.players[20];
      p.id30 = 5000 + i;
      w.players.push_back(p);
      w.dev.push_back(w.dev[20]);
      w.teams[1].roster.push_back(uint32_t(w.players.size() - 1));
    }
    w.finance.transfer = w.finance.transfer_snapshot = kE6Budget;
    w.finance.ledger = {{uint64_t(0x142) | uint64_t(0x20A70) << 32, 0, 5}};
    const Deal d = add_deal(w, kE6Fee);
    CHECK(w.teams[0].roster.size() == 30 && w.teams[1].roster.size() == 32 && w.finance.pending.empty());
    const CommandReport rep = run_user_command(w, t, accept(d), nullptr);
    CHECK(rep.result == CommandResult::Done && !rep.executed && rep.activation == make_date(2023, 1, 16));
    run_due_user_deals(w, t, make_date(2023, 1, 16), nullptr, nullptr);
    CHECK(w.finance.transfer == 510744 && w.finance.transfer_snapshot == kE6Budget);
    CHECK(w.finance.ledger.size() == 2 && w.finance.ledger[0].kind == 5 && w.finance.ledger[0].amount == 0);
    CHECK(w.finance.ledger.size() == 2 && w.finance.ledger[1].ref == (uint64_t(kTarget) | uint64_t(1000 + kTarget) << 32));
    CHECK(w.finance.ledger.size() == 2 && w.finance.ledger[1].amount == -kE6Fee && w.finance.ledger[1].kind == 1);
    bool pending_free = true;
    for (const auto& e : w.finance.pending) pending_free = pending_free && (e.ref >> 32) == 0;
    CHECK(pending_free);
    CHECK(w.teams[0].roster.size() == 31 && w.teams[0].roster.back() == kTarget && w.teams[1].roster.size() == 31 && !in_roster(w, 1, kTarget));
  }
  {  // E3 (a): window closed (10 February): D = the next window start (1 July)
    World w = make_world(make_date(2023, 2, 10));
    const Deal d = add_deal(w);
    const CommandReport rep = run_user_command(w, t, accept(d), nullptr);
    CHECK(rep.result == CommandResult::Done && !rep.executed && rep.activation == make_date(2023, 7, 1));
  }
  {  // E3 (b): fee above the budget: no funds check, the budget goes negative
    World w = make_world(make_date(2023, 1, 31));
    w.finance.transfer = 100000;
    const Deal d = add_deal(w);
    CHECK(run_user_command(w, t, accept(d), nullptr).executed);
    CHECK(w.finance.transfer == 100000 - kFee && in_roster(w, 0, kTarget));
  }
  {  // E3 (d): pending table full: no reservation, commitment unchanged by it, the deal still executes
    World w = make_world(make_date(2023, 1, 31));
    for (uint32_t i = 0; i < 34; ++i) w.finance.pending.push_back({uint64_t(100 + i) | uint64_t(7) << 32, 0});
    const auto pend = w.finance.pending;
    const Deal d = add_deal(w);
    CHECK(run_user_command(w, t, accept(d), nullptr).executed);
    CHECK(w.finance.wage_commit == 0 && w.finance.pending.size() == 34 && w.finance.pending[0].ref == pend[0].ref);
  }
  {  // The earlier rounds' contracts are unregistered with the deal (ContractStation_PostDeal_A / _B / _C); other slots keep theirs. A loan offer
     // left registered would send a later purchase of the same player down the borrowed-player route (E3 (g)): paid for, never moved.
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    std::vector<uint16_t> old;
    for (size_t n : {0, 1}) {
      Contract c = *find_contract(w.deals.station, n == 0 ? d.pc : d.tc);
      c.id = kNoContract;
      old.push_back(register_contract(w.deals.station, c, 1));
      auto& rounds = w.deals.lists[0][0].negotiations[n].rounds;
      rounds.insert(rounds.begin(), {old.back(), 1, kDateInvalid, kDateInvalid});
    }
    CHECK(superseded_contracts(w.deals, w.deals.lists[0][0].negotiations).size() == 4);  // nothing agreed yet: no contract is kept
    CHECK(run_user_command(w, t, accept(d), nullptr).executed && in_roster(w, 0, kTarget));
    CHECK(!find_contract(w.deals.station, old[0]) && !find_contract(w.deals.station, old[1]));
    CHECK(status_of(w, d.pc) == 4 && status_of(w, d.tc) == 4 && status_of(w, d.rival) == 1 && w.deals.station.contracts.size() == 3);
  }
  {  // The same for a renewal agreed after a counter (0x10C0008)
    World w = make_world(make_date(2023, 1, 31));
    Contract c;
    c.kind = kContractPlayer; c.subject = w.teams[0].roster[0]; c.buyer = kUser; c.wage = kWage; c.end = kEnd;
    const uint16_t first = register_contract(w.deals.station, c, 1), agreed = register_contract(w.deals.station, c, 3);
    w.deals.lists[2].push_back({{Negotiation{{{first, 1, kDateInvalid, kDateInvalid}, {agreed, 2, kDateInvalid, kDateInvalid}}}}});
    CHECK(accept_renewal_contract(w, agreed, w.date, nullptr, nullptr));
    CHECK(!find_contract(w.deals.station, first) && status_of(w, agreed) == 4);
  }
  {  // E3 (e): user squad of 40: not appended, slot 0 still the user club (Team_Squad_AddPlayer refuses the 41st)
    World w = make_world(make_date(2023, 1, 31), 40);
    CHECK(w.teams[0].roster.size() == 40);
    const Deal d = add_deal(w);
    CHECK(run_user_command(w, t, accept(d), nullptr).executed);
    CHECK(w.teams[0].roster.size() == 40 && !in_roster(w, 0, kTarget) && !in_roster(w, 1, kTarget));
    CHECK(w.players[kTarget].team0 == kUser && !w.squad_meter.find(kTarget));
  }
  {  // E3 (f): unsupported deals and command ids change nothing
    for (int k = 0; k < 4; ++k) {
      World w = make_world(make_date(2023, 1, 31));
      Deal d;
      if (k == 0) d = add_deal(w, kFee, make_date(2023, 6, 30));      // a loan
      else if (k == 1) d = add_deal(w, kFee, kDateInvalid, {3});      // exchange players
      else d = add_deal(w);
      if (k == 2) continue;                                           // the v105 case is supported since session 133 (E3 (g))
      UserCommand cmd = accept(d);
      if (k == 3) cmd.id = 0x11;                                      // not ported
      const auto s0 = snap(w);
      CHECK(run_user_command(w, t, cmd, nullptr).result == CommandResult::Unsupported);
      CHECK(snap(w) == s0);
    }
  }
  {  // E3 (g): PostDeal_B's v105 (session 133): a registered loan TeamContract for the same player, buyer and seller sends the purchase to
     // the mode-1 path (0x10C0009): no mode-0 queue entry and no Mode0 squad move; ExecuteDeal_B's kind-3 record when due, else queued_b.
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    Contract l;
    l.kind = kContractTeam; l.subject = kSeller; l.player = kTarget; l.buyer = kUser; l.loan_date = make_date(2023, 6, 30);
    register_contract(w.deals.station, l, 5);
    w.players[kTarget].f14a |= 1u;                     // on loan until 30 June (the state the loan contract describes)
    w.players[kTarget].loan_end = l.loan_date;
    const auto rosters = std::make_pair(w.teams[0].roster, w.teams[1].roster);
    DealsReport rr;
    const CommandReport rep = run_user_command(w, t, accept(d), &rr);
    CHECK(rep.result == CommandResult::Done);
    CHECK(w.deals.queued.empty());
    bool msg1 = false;
    for (const auto& m : rr.station_messages) msg1 = msg1 || m.first == kMsgDealList1;
    CHECK(msg1);
    CHECK(std::make_pair(w.teams[0].roster, w.teams[1].roster) == rosters);   // kind 3: no squad change
    std::printf("  v105 purchase: %s\n", rep.executed ? "executed (ExecuteDeal_B)" : "queued (mode 1)");
    if (rep.executed) {
      CHECK(w.deals.queued_b.empty() && (w.players[kTarget].f14a & 1u) == 0 && w.players[kTarget].loan_end == 0);
    } else {
      CHECK(w.deals.queued_b.size() == 1);
    }
  }
  {  // E4 (a): unknown ids, a bad slot, two contracts of one kind: Invalid, no change
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    const auto s0 = snap(w);
    CHECK(run_user_command(w, t, {{}, kCmdAcceptPurchase, 200, d.tc, 0}, nullptr).result == CommandResult::Invalid);
    CHECK(run_user_command(w, t, {{}, kCmdAcceptPurchase, d.pc, d.tc, 7}, nullptr).result == CommandResult::Invalid);
    CHECK(run_user_command(w, t, {{}, kCmdAcceptPurchase, d.pc, d.rival, 0}, nullptr).result == CommandResult::Invalid);
    CHECK(snap(w) == s0);
  }
  {  // E4 (b): the PlayerContract's round is the user's own proposal (kind 1, buyer = user): its answer is skipped, PostDeal_B runs
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    w.deals.lists[0][0].negotiations[0].rounds.pop_back();  // last round = the user's kind-1 offer
    // The CPU's acceptance left it at status 3 (PostDeal_B needs every slot contract at 3 or 4); status 1 is refused below.
    for (Contract& c : w.deals.station.contracts) if (c.id == d.pc) c.status = 3;
    CHECK(run_user_command(w, t, accept(d), nullptr).executed);
    CHECK(w.finance.pending.empty() && w.finance.wage_commit == 0);    // no kind-0 commitment
    CHECK(w.finance.transfer == 1000000 - kFee && in_roster(w, 0, kTarget));
  }
  {  // E4 (b2): an own-proposal round still at status 1: PostDeal_B would return after the answers; refused before any change
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    w.deals.lists[0][0].negotiations[0].rounds.pop_back();
    const World before = w;
    CHECK(run_user_command(w, t, accept(d), nullptr).result == CommandResult::Unsupported);
    CHECK(snap(before) == snap(w));
  }
  {  // Session 128 (FINDINGS "IA2b"): a list-2 renewal of the same player in force (status 5) is not closed by the acceptance
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    Contract rn;
    rn.kind = kContractPlayer; rn.subject = kTarget; rn.buyer = kUser; rn.wage = 900; rn.end = kEnd;
    const uint16_t id = register_contract(w.deals.station, rn, 5);
    Negotiation n;
    n.rounds = {{id, 2, kDateInvalid, kDateInvalid}};
    w.deals.lists[2].push_back({{n}});
    CHECK(run_user_command(w, t, accept(d), nullptr).result == CommandResult::Done);
    CHECK(status_of(w, id) == 5 && status_of(w, d.rival) == 1);
  }
  {  // E4 (c): the same command again on the same day (static reading, unverified: no guard was read)
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    run_user_command(w, t, accept(d), nullptr);
    const CommandReport again = run_user_command(w, t, accept(d), nullptr);
    CHECK(again.result == CommandResult::Done);
    CHECK(w.finance.transfer == 1000000 - 2 * kFee && w.finance.ledger.size() == 2);  // charged twice
    bool issue = false;
    for (const auto& s : again.issues) issue = issue || s.find("Team_Squad_RemovePlayer finds no entry") != std::string::npos;
    CHECK(issue);  // the seller no longer holds him: reported
  }
  {  // E5: save / load before the command, with the deal queued, and after the execution
    auto straight = [&](World w) {
      run_user_command(w, t, accept({0, 1, 2}), nullptr);
      for (uint32_t day = make_date(2023, 1, 15); !date_before(make_date(2023, 1, 17), day); day = date_from_day_number(day_number(day) + 1)) {
        w.date = day;
        run_due_user_deals(w, t, day, nullptr, nullptr);
        station_daily_step(w.deals, day, nullptr, nullptr, nullptr);
      }
      return w;
    };
    World w0 = make_world(make_date(2023, 1, 15));
    const Deal d = add_deal(w0);
    CHECK(d.pc == 0 && d.tc == 1 && d.rival == 2);
    const World want = straight(w0);
    CHECK(snap(straight(load_world(save_career(w0)).world)) == snap(want));  // before the command
    World q = w0;
    run_user_command(q, t, accept(d), nullptr);
    World ql = load_world(save_career(q)).world;                             // queued deal saved
    CHECK(ql.deals.queued == q.deals.queued);
    for (World* x : {&q, &ql})
      for (uint32_t day : {make_date(2023, 1, 15), make_date(2023, 1, 16), make_date(2023, 1, 17)}) {
        x->date = day;
        run_due_user_deals(*x, t, day, nullptr, nullptr);
        station_daily_step(x->deals, day, nullptr, nullptr, nullptr);
      }
    CHECK(snap(ql) == snap(q) && snap(q) == snap(want));
    CHECK(snap(load_world(save_career(want)).world) == snap(want));          // after the execution
  }
  {  // The negotiation screen's own messages: the accepted purchase before what the deal posts, the ended talks, the player's list boxes.
    const auto ids = [](const World& w) {
      std::vector<uint32_t> v;
      for (const auto& m : w.messages) if (m.id != 0xFF) v.push_back(m.id);
      return v;
    };
    World w = make_world(make_date(2023, 1, 31));
    w.messages.assign(20, new_message(0xFF));
    w.scene_active = true;
    const Deal d = add_deal(w);
    World ended = w;
    CHECK(run_user_command(w, t, accept({d.pc, 999, 0})).result == CommandResult::Invalid && ids(w).empty());
    w.deals.lists[0][0].negotiations[0].rounds.push_back({d.pc, 1, kDateInvalid, kDateInvalid});  // offer, counter, offer ...
    w.deals.lists[0][0].negotiations[0].rounds.push_back({d.pc, 2, kDateInvalid, kDateInvalid});  // ... and its answer: (4 - 1) / 2 = 1
    CHECK(run_user_command(w, t, accept(d)).result == CommandResult::Done);
    CHECK((ids(w) == std::vector<uint32_t>{msg::kPurchaseAccepted, msg::kNewSigning, msg::kPlayerJoined, msg::kPlayerJoinedNote}));
    CHECK(w.messages[0].a == (kTarget | uint64_t(w.players[kTarget].id30) << 32) && w.messages[0].w28 == 1 && w.messages[0].w2a == 0);
    CHECK(end_negotiations(ended, 0, 0).result == CommandResult::Done && ids(ended) == std::vector<uint32_t>{msg::kTalksEndedByUser});
    CHECK(end_negotiations(ended, 0, 0).result == CommandResult::Done && ids(ended).size() == 1);  // an empty slot has no player

    World l = make_world(make_date(2023, 1, 31));
    l.messages.assign(20, new_message(0xFF));
    CHECK(set_player_listing(l, 3, {.loan = true}).result == CommandResult::Done && l.players[3].f14a == 4 && ids(l).empty());
    CHECK(set_player_listing(l, 3, {.transfer = true, .loan = true}).result == CommandResult::Done && l.players[3].f14a == 6);
    CHECK(set_player_listing(l, 3, {.refuse_all = true, .transfer = true, .above_value = true}).result == CommandResult::Done && l.players[3].f14a == 0);
    CHECK((ids(l) == std::vector<uint32_t>{msg::kTransferListed}) && l.deals.offer_policy.at(3) == kRefuseOffers);
    CHECK(set_player_listing(l, 3, {.above_value = true}).result == CommandResult::Done && l.deals.offer_policy.at(3) == kOffersAboveValue);
    CHECK(set_player_listing(l, 3, {.loan = true}).result == CommandResult::Done && l.deals.offer_policy.empty());
    CHECK(set_player_listing(l, kTarget, {.transfer = true}).result == CommandResult::Invalid && l.players[kTarget].f14a == 0);
    // No renewal for him: his talks end, he leaves the lists and is not asked again.
    Contract own;
    own.kind = kContractPlayer; own.subject = 3; own.buyer = kUser; own.wage = kWage; own.end = kEnd;
    l.deals.lists[2].push_back({{{{{register_contract(l.deals.station, own, 1), 1, kDateInvalid, kDateInvalid}}}}});
    l.players[3].f14a = 6;
    CHECK(refuse_renewal(l, 1).result == CommandResult::Invalid && l.deals.entry_state.empty());
    CHECK(refuse_renewal(l, 0).result == CommandResult::Done && l.deals.entry_state.at(3) == kEntryNoRenewal && l.players[3].f14a == 0);
    CHECK(l.deals.lists[2][0].negotiations.empty());
  }
  {  // A player released: free today for a severance, his contract gone; the eleventh is the last who may not go.
    World w = make_world(make_date(2023, 1, 20));
    w.finance.wage_commit = 77;
    w.players[3].f14a = 6;
    w.players[3].days_out = 9;
    Contract held;
    held.kind = kContractPlayer; held.subject = 3; held.buyer = kUser; held.wage = kWage; held.end = kEnd;
    w.deals.entries_known = true;
    w.deals.entries.push_back(reference(*find_contract(w.deals.station, register_contract(w.deals.station, held, 4))));
    UserCommand release;
    release.id = kCmdRelease;
    release.player = 3;
    const auto code = [&](const World& at) { return check_command(at, t, release).precheck.code; };
    World small = w, lent = w, foreign = w;
    small.teams[0].roster.resize(11);
    lent.players[3].f14a |= 1;
    CHECK(code(w) == 1 && code(small) == 2 && code(lent) == 7);
    release.player = kTarget;
    CHECK(run_user_command(foreign, t, release).result == CommandResult::Invalid && snap(foreign) == snap(w));
    release.player = 3;
    CHECK(severance(w, 3) == 2 * (1000 / 10));   // a year and a half to go: two years, a tenth of the wage each
    const CommandReport r = run_user_command(w, t, release);
    CHECK(r.result == CommandResult::Done && r.executed);
    const Player& p = w.players[3];
    CHECK(w.teams[0].roster.size() == 19 && p.team0 == 0xFFFFFFFFu && p.loan_owner == kUser && (p.w13c & 0xF) == 2 && p.contract_year == 0 && p.f14a == 0 && p.days_out == 9);
    CHECK(w.deals.entries.empty() && w.deals.station.contracts.empty() && !w.squad_meter.find(3));
    const auto& f = w.finance;
    CHECK(f.transfer == 1000000 - 200 && f.last_severance == -200 && f.severance_total == -200 && f.wage_commit == 1000 && f.severances.size() == 1 &&
          f.severances[0].amount == -200 && f.severance_rest == 0 && f.ledger.empty());
    const BudgetChange told = take_budget_change(w), again = take_budget_change(w);
    CHECK(told.transfer == -200 && told.salary == 1000 && !again.transfer && !again.salary && f.severance_total == -200);
    for (uint32_t i = 4; i < 14; ++i) book_severance(w, i);   // the eleventh has no row of his own
    CHECK(f.severances.size() == 10 && f.severance_rest == -200 && f.severance_total == 11 * -200);
  }
  {  // New terms taken back: the last round goes everywhere, its contract is released, and the club's answer stands again.
    World w = make_world(make_date(2023, 1, 20));
    const UserCommand talks = add_talks(w, false);
    const size_t held = w.deals.station.contracts.size();
    TrackerSlot& slot = w.deals.lists[0][0];
    for (Negotiation& n : slot.negotiations) {   // a new fee; the player's terms are sent again unchanged, on the same contract
      const Contract* before = find_contract(w.deals.station, n.rounds.back().contract);
      uint16_t id = before->id;
      if (before->kind == kContractTeam) {
        Contract next = *before;
        next.id = kNoContract;
        id = register_contract(w.deals.station, next, 1);
      }
      n.rounds.push_back({id, 1, w.date, make_date(2023, 1, 25)});
      w.deals.agent_lists[find_contract(w.deals.station, id)->kind].push_back(n);
      agent_post(w.deals, n, {}, kUser);
    }
    w.deals.agent_posted.back().negotiation.rounds.pop_back();   // the agent's copy without the new round keeps its two
    const auto sent = snap(w);
    CHECK(withdraw_new_terms(w, 0, 1).result == CommandResult::Invalid && withdraw_new_terms(w, 3, 0).result == CommandResult::Invalid && snap(w) == sent);
    CHECK(withdraw_new_terms(w, 0, 0).result == CommandResult::Done);
    CHECK(w.deals.station.contracts.size() == held && find_contract(w.deals.station, talks.contract_a) && find_contract(w.deals.station, talks.contract_b));
    CHECK(w.deals.lists[0][0].negotiations.size() == 2 && w.deals.agent_posted.size() == 2);
    for (const Negotiation& n : w.deals.lists[0][0].negotiations) CHECK(n.rounds.size() == 2 && n.rounds.back().kind == 2);
    for (const auto& posted : w.deals.agent_posted) CHECK(posted.negotiation.rounds.size() == 2);
    for (const auto& list : w.deals.agent_lists) CHECK(list.empty());
    const auto answered = snap(w);
    CHECK(withdraw_new_terms(w, 0, 0).result == CommandResult::Done && snap(w) == answered);   // the last word is not his: nothing goes
    World f = make_world(make_date(2023, 1, 20));   // his first offer alone: the talks close today
    add_talks(f, true);
    f.deals.lists[0][0].negotiations[0].rounds.pop_back();
    CHECK(withdraw_new_terms(f, 0, 0).result == CommandResult::Done && f.deals.lists[0].empty() && f.deals.station.contracts.empty());
  }
  {  // End negotiations (UI action 0x140CC34B0 -> UserClubTracker_CloseSlot(list, index, 0)): the slot empties, the last round's live
     // contract goes to status 2 and every live contract of the negotiation is released tomorrow (deferred), not today.
    World w = make_world(make_date(2023, 1, 31));
    const Deal d = add_deal(w);
    const size_t before = w.deals.station.contracts.size();
    const auto s0 = snap(w);
    CHECK(end_negotiations(w, 0, 7, nullptr).result == CommandResult::Invalid && snap(w) == s0);   // no such slot: nothing changes
    CHECK(end_negotiations(w, 3, 0, nullptr).result == CommandResult::Invalid && snap(w) == s0);   // no such list
    CHECK(end_negotiations(w, 0, 0, nullptr).result == CommandResult::Done);
    CHECK(w.deals.lists[0][0].negotiations.empty());
    CHECK(w.deals.station.contracts.size() == before);                        // still registered today
    bool pc2 = false;
    for (const Contract& c : w.deals.station.contracts) if (c.id == d.pc) pc2 = c.status == 2;
    CHECK(pc2);
    CHECK(!w.deals.station.deferred.empty() && w.deals.station.deferred.back().date == make_date(2023, 2, 1));
  }
  std::printf("%s (%d failures)\n", fails ? "user_commands_unit_test: FAILED" : "user_commands_unit_test: ok", fails);
  return fails ? 1 : 0;
}
